// ReportCamera.h - the intro ("report") camera: letterbox bars and an escape sequence started by
// a key or a follow-path event (original name and directory: __FILE__ "e:\ubi_projects\
// silenthunter_root\silenthunter3\src\camera\camerabehavior\ReportCamera.h"; EngAlloc lines 44
// and 74 must stay).
#ifndef CAMERABEHAVIOR_REPORTCAMERA_H
#define CAMERABEHAVIOR_REPORTCAMERA_H
#include "CBCommon.h"

#define REPORTCAMERA_CLASSID 0x3AAADC69
#define REPORTFLAGS_ID       0x226E57A4     // the shared flags object in library 0x2AB52F64
#define REPORTFLAGS_MSG      0x7DBC4114     // its Message: -> CReportFlags *

struct CReportFlags { bool m_bShow, m_bHide; };     // +0x28 of the shared object (names not attested)

class CReportCamera : public sRenderController
{
public:
    bool         m_bStarted;        // +0x40
    int          _unk_0x44;         // +0x44
    bool         m_bDraw;           // +0x48
    int          m_nEscapeKey;      // +0x4C  "EscapeKey"
    float        m_fEscapeTime;     // +0x50  "EscapeTime"
    float        m_fDecelTime;      // +0x54  "DecelTime"
    float        m_fDecelCoef;      // +0x58  "DecelCoef"
    char        *m_szEscapeEvent;   // +0x5C  "EscapeEventName"
    int          _unk_0x60;         // +0x60
    sMaterial   *m_pMat;            // +0x64
    bool         m_bEscape;         // +0x68
    Transform3D  m_Tr;              // +0x6C  the camera's world transform at the escape
    float        m_fTime;           // +0xA0
    sObject     *m_pOwner;          // +0xA4
    sRefTarget  *m_pFlags;          // +0xA8  CReportFlags at +0x28

    CReportCamera(sRuntimeInstance **list, sObject *owner);
    CReportCamera(CReportCamera &other) : sRenderController(other) { STAB_DO(m_bStarted = false; _unk_0x44 = 0; m_bDraw = other.m_bDraw; m_nEscapeKey = other.m_nEscapeKey; m_fEscapeTime = other.m_fEscapeTime; m_fDecelTime = other.m_fDecelTime; m_fDecelCoef = other.m_fDecelCoef; _unk_0x60 = 0; m_bEscape = false; m_fTime = 0; m_pOwner = other.m_pOwner; m_pFlags = other.m_pFlags; m_pMat = new(__FILE__, __LINE__) sMaterial(0xFE, 0, 0, 0, 0, 0, 0, 0); m_szEscapeEvent = 0; if (other.m_szEscapeEvent) m_szEscapeEvent = strcpy((char *)EngAlloc(strlen(other.m_szEscapeEvent) + 1, __FILE__, __LINE__), other.m_szEscapeEvent)) }    // GD-05: the clone had garbage members (ReportCamera.cpp includes Stability.h first)
    virtual __forceinline ~CReportCamera()   // FITTED (cbr pass): ??_G inlines the body
    {
        delete m_pMat;
        if (m_szEscapeEvent) EngFree(m_szEscapeEvent);
    }
    virtual unsigned int GetClassID() { return REPORTCAMERA_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == REPORTCAMERA_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CReportCamera(*this); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
    virtual void Action(float dt);
    virtual bool Render(sCamera *cam, Transform3D *tr, bool b);
    virtual void StartEscape();     // 16
};

class CRuntimeReportCamera : public CRuntimeProps
{
public:
    CRuntimeReportCamera();
    virtual unsigned int GetClassID() { return REPORTCAMERA_CLASSID; }
    // The runtime class "ReportCamera" (render controller, category 1001).  Properties:
    //   EscapeKey        key code (input) meant to start the escape
    //   EscapeTime       total time to reach the final point [s]
    //   EscapeEventName  follow-path event that starts the escape
    //   DecelTime        part of EscapeTime used for deceleration [s]
    //   DecelCoef        part (0..1) of the distance used for deceleration
    // See ReportCamera.cpp for what this reconstruction does with them.
    //
    //
    //
    //
    //
    //
    //
    // (The comment lines here keep CreateInstance's EngAlloc on its original line, 74.)
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CReportCamera(list, (sObject *)id0); }
};

#endif // CAMERABEHAVIOR_REPORTCAMERA_H
