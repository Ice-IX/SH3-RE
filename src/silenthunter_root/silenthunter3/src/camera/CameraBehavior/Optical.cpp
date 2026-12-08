// Optical.cpp - "Optical", the exported COptical (CameraBehavior.act, __FILE__ .\Optical.cpp;
// EngAlloc lines 25-28 and 61 must stay).
#include <string.h>
#include "Optical.h"

#define OP_MIN(a, b) ((a) < (b) ? (a) : (b))
#define OP_MAX(a, b) ((a) > (b) ? (a) : (b))
#define OP_F(p) (*(float *)&(p))
#define CAMF(cam, ofs) FLD(float, cam, ofs)
#include "../../Stability/Stability.h"
// Optical: the zoom of an optical camera (periscope, binoculars, UZO...).  While its camera is active the scene camera's field of view is the saved one divided by the zoom factor, and its
// near clip distance is zoom * near / 2 (so that the magnified view does not clip close to the lens); deactivation restores the saved values.  Zoom is limited to [MinZoom, MaxZoom]; the
// optional "ZoomLevels" list gives fixed steps (the first level is used at start).  The camera manager reads the current zoom factor with 0xCE48E01E every frame and stores it
// in the scene root (see CameraManager.cpp, Action).
// (The comment lines here pad the EngAlloc calls to their original lines 25-28 and 61.)
//
// FUNCTION: CAMERABEHAVIOR 0x10007d60
CRuntimeOptical::CRuntimeOptical()
{
    ExportClass("Optical", "Optical", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("MinZoom", "float?=1", "Minimum zoom value", (void *)offsetof(COptical, m_fMinZoom), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxZoom", "float?=20", "Maximum zoom value", (void *)offsetof(COptical, m_fMaxZoom), 4,
        new(__FILE__, __LINE__) CListProp("ZoomLevels", "Zoom levels", (void *)offsetof(COptical, m_pLevels), (void *)offsetof(COptical, m_nLevels), 4,
        new(__FILE__, __LINE__) CCopyProp("Zoom", "float", "", (void *)0, 4, 0), 0))));
}
ENG_ASSERT_OFFSET(COptical, m_fMinZoom, 0x44);
ENG_ASSERT_OFFSET(COptical, m_fMaxZoom, 0x48);
ENG_ASSERT_OFFSET(COptical, m_pLevels, 0x60);
ENG_ASSERT_OFFSET(COptical, m_nLevels, 0x5c);
CRuntimeOptical g_OpticalClass;

// FUNCTION: CAMERABEHAVIOR 0x10008000
COptical::COptical(sRuntimeInstance **list, sObject *) : sController(list)
{
    m_fMinZoom = 1.0f;
    m_fMaxZoom = 10.0f;
    m_fZoom = 1.0f;
    m_nLevels = 0;
    m_pLevels = 0;
    Initialize();
    m_bActive = false;
    m_bInit = false;
}

// Zoom messages (Message below): 0xCE48E01F set zoom = p1 (float); 0xCE48E020 / 0xCE48E021
// zoom in / out by the factor (1 +- p1), clamped; 0xCE48E022 step to the next (p1 != 0) or
// previous zoom level, p2 != 0 wrapping around at the ends; all of them answer the new zoom.
// 0xCE48E005 / 0xCE48E004 apply / restore the camera parameters.
//
//
//
// FUNCTION: CAMERABEHAVIOR 0x10008090
COptical::COptical(COptical &other) : sController(other)
{
    m_fMinZoom = other.m_fMinZoom;
    m_fMaxZoom = other.m_fMaxZoom;
    m_fZoom = other.m_fZoom;
    m_nLevels = other.m_nLevels;
    if (!m_nLevels) m_pLevels = 0;
    else {
        m_pLevels = new(__FILE__, __LINE__) float[m_nLevels];
        memcpy(m_pLevels, other.m_pLevels, m_nLevels * 4); }
    Initialize();
    m_bActive = false;
    m_bInit = false;
}

// FUNCTION: CAMERABEHAVIOR 0x10007ed0
sRuntimeClass *COptical::GetRuntimeClass() { return &g_OpticalClass; }

// FUNCTION: CAMERABEHAVIOR 0x10007ee0
void COptical::Action(float dt)
{
    if (!m_bInit) {
        m_bInit = true;
        if (m_nLevels)
            m_fZoom = m_pLevels[0];
    }
}

// FUNCTION: CAMERABEHAVIOR 0x10007f00
void COptical::Initialize()
{
    if (sCamera::camlist) {
        m_fFov = sCamera::camlist->_unk_0xe4;
        m_fNear = sCamera::camlist->zNear;
        m_fFar = sCamera::camlist->zFar;
    } else {
        m_fFov = 0;
        m_fNear = 0;
        m_fFar = 0;
    }
}

// FUNCTION: CAMERABEHAVIOR 0x10007f50
void COptical::SetZoom(float zoom)
{
    sCamera *cam = sCamera::camlist;
    if (!cam)
        return;
    float fov = zoom == 1.0f ? m_fFov : m_fFov / zoom;
    float znear = zoom == 1.0f ? m_fNear : zoom * m_fNear * 0.5f;
    cam->SetParameters(CAMF(cam, 0xB4), CAMF(cam, 0xB8), CAMF(cam, 0xBC), CAMF(cam, 0xC0), cam->zFar, znear, fov, 1.0f, 0, 0);
}

// FUNCTION: CAMERABEHAVIOR 0x10008160
void COptical::ApplyParams(bool restore)
{
    if (restore) {
        if (!m_bActive)
            return;
    } else if (m_bActive)
        return;
    sCamera *cam = sCamera::camlist;
    if (!cam)
        return;
    if (!restore) {
        m_fFov = cam->_unk_0xe4;
        m_fNear = cam->zNear;
        m_fFar = cam->zFar;
        SetZoom(m_fZoom);
        return;
    }
    cam->SetParameters(CAMF(cam, 0xB4), CAMF(cam, 0xB8), CAMF(cam, 0xBC), CAMF(cam, 0xC0), m_fFar, m_fNear, m_fFov, 1.0f, 0, 0);
}

// FUNCTION: CAMERABEHAVIOR 0x100081f0
int COptical::Message(int msg, unsigned int p1, unsigned int p2)
{
    float z;
    switch (msg) {
    case 0xCE48E005:
        ApplyParams(false);
        m_bActive = true;
        Reset();
        return 0;
    case 0xCE48E004:
        ApplyParams(true);
        m_bActive = false;
        Stop();
        return 0;
    case 0xCE48E022: {
        int n = m_nLevels;
        if (n) {
            int i;
            if (p1) {
                for (i = 0; i < m_nLevels; i++)
                    if (!(m_fZoom >= m_pLevels[i]))     // NaN breaks too: test ah,1 / jne (rsw pass)
                        break;
                if (i == n)
                    i = p2 ? 0 : n - 1;
            } else {
                for (i = n - 1; i >= 0; i--)
                    if (!(m_fZoom <= m_pLevels[i]))     // test ah,41h / jp (rsw pass)
                        break;
                if (i == -1)
                    i = p2 ? n - 1 : 0;
            }
            SetZoom(m_fZoom = m_pLevels[i]);
        }
        return *(int *)&m_fZoom; }
    case 0xCE48E01F:
        SetZoom(m_fZoom = STAB_SEL(!(OP_F(p1) > 0.0f) ? 1.0f : OP_F(p1), OP_F(p1)));     // GD-14: a zero / negative / NaN zoom broke the projection
        return p1;
    case 0xCE48E020:
        z = (OP_F(p1) + 1.0f) * m_fZoom;
        SetZoom(m_fZoom = OP_MIN(OP_MAX(z, m_fMinZoom), m_fMaxZoom));
        return *(int *)&m_fZoom;
    case 0xCE48E021:
        z = (1.0f - OP_F(p1)) * m_fZoom;
        SetZoom(m_fZoom = OP_MIN(OP_MAX(z, m_fMinZoom), m_fMaxZoom));
    case 0xCE48E01E:
        return *(int *)&m_fZoom;
    }
    return 0;
}

// FUNCTION: CAMERABEHAVIOR 0x100084c0
COptical::~COptical()
{
    ApplyParams(true);
    if (m_pLevels)
        EngFree(m_pLevels);
}

// Header (Optical.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x10007cc0
// COptical::GetClassID (exported inline: emitted with the class definition, first in the object)
// FUNCTION: CAMERABEHAVIOR 0x10007cd0
// COptical::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10007d00
// COptical::operator= (implicit, exported)
// FUNCTION: CAMERABEHAVIOR 0x10007ea0
// CRuntimeOptical::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10008460
// COptical::Clone
// FUNCTION: CAMERABEHAVIOR 0x10008490
// CRuntimeOptical::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x10008530
// COptical::`vector deleting destructor'
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
