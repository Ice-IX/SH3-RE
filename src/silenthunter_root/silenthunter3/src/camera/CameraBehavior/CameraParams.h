// CameraParams.h - sets the projection and viewport of the active camera (original name and
// directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\camera\camerabehavior\
// CameraParams.h"; EngAlloc lines 25 (Clone) and 51 (CreateInstance) must stay).
#ifndef CAMERABEHAVIOR_CAMERAPARAMS_H
#define CAMERABEHAVIOR_CAMERAPARAMS_H
#include "CBCommon.h"

#define CAMERAPARAMS_CLASSID     0x3A291DA6
#define CAMERAPARAMS_CFG_CLASSID 0x17A39167

class CCameraParams : public sController
{
public:
    CCameraParams(sRuntimeInstance **list, sObject *owner = 0);
    CCameraParams(CCameraParams &other);
    virtual ~CCameraParams();
    virtual unsigned int GetClassID() { return CAMERAPARAMS_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == CAMERAPARAMS_CLASSID || sController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void Apply(bool restore);               // 14: projection
    virtual void ApplyViewport(bool restore);       // 15: viewport
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CCameraParams(*this); }

    float m_fAngle;                 // +0x40  "AngularAngle" [deg]
    float m_fClip;                  // +0x44  "ClipDistance" [0.1 m]
    float m_fFar;                   // +0x48  "FarDistance" [0.1 m]
    bool  m_bFreeMode;              // +0x4C  "FreeMode"
    int   m_nEnvironment;           // +0x50  "Environment"
    float m_Viewport[4];            // +0x54  "Viewport": Left, Right, Top, Bottom
    float m_fSavedFov;              // +0x64  the camera's parameters before Apply
    float m_fSavedNear;             // +0x68
    float m_fSavedFar;              // +0x6C
    float m_SavedViewport[4];       // +0x70
    float m_fZoom;                  // +0x80  pending field-of-view change
    bool  m_bActive;                // +0x84
};

class CRuntimeCameraParams : public CRuntimeProps
{
public:
    CRuntimeCameraParams();
    virtual unsigned int GetClassID() { return CAMERAPARAMS_CLASSID; }
    // The runtime class "CameraParams" (category 1000); its properties are listed in
    // CameraParams.cpp.  CameraParamsCfg below is the configurator controller that applies
    // its own CameraParams values to the n-th CameraParams instance.
    // (These comment lines keep CreateInstance's EngAlloc on its original line.)
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int) { return new(__FILE__, __LINE__) CCameraParams(list, (sObject *)id0); }
    // (EngAlloc line 51: the original's push 0x33)
};

typedef TConfiguratorCtl<CCameraParams, CAMERAPARAMS_CFG_CLASSID, CRuntimeCameraParams> CameraParamsCfg;
// C++: an explicit specialization of a static data member without an initializer only declares it (VC7.1 took
// CameraParams.cpp's rtClass line as the definition).  An initializer on that same line keeps its EngAlloc lines.
#if _MSC_VER >= 1900
#define CAMERAPARAMS_RTCLASS_INIT {}
#else
#define CAMERAPARAMS_RTCLASS_INIT
#endif

#endif // CAMERABEHAVIOR_CAMERAPARAMS_H
