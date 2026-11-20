// Focusable3DObj.h - the "Focusable3DObj" user data (a clickable object of the 3D interior: a
// tooltip and a command, active for a list of cameras) (__FILE__ "e:\ubi_projects\
// silenthunter_root\silenthunter3\src\sh3controllers\Focusable3DObj.h"; EngAlloc lines 37 (Clone)
// and 49 (CreateInstance) must stay).  Member names follow the property names.
#ifndef SH3CONTROLLERS_FOCUSABLE3DOBJ_H
#define SH3CONTROLLERS_FOCUSABLE3DOBJ_H
#include "SH3CtlCommon.h"

#define FOCUSABLE3DOBJ_CLASSID 0x367C55E0
#define MSG_FIND_COMMAND       0x4B2D5A27   // Message: a = object; returns it if it has a matching command

class Focusable3DObj : public sRenderController
{
public:
    int   m_nTooltip;               // +0x40  "Tooltip"
    char  m_Command[0x20];          // +0x44  "Command"
    int   m_nParam;                 // +0x64  "Param"
    bool  m_bAllowSelection;        // +0x68  "AllowSelection"
    bool  m_bHide;                  // +0x69  "Hide"
    sRuntimeInstance *m_pLink;      // +0x6C  "Link"
    int   m_nCameras;               // +0x70  "CamerasList"
    int  *m_pCameras;               // +0x74

    __forceinline Focusable3DObj(sRuntimeInstance **list) : sRenderController(list)   // FITTED __forceinline
    { m_nTooltip = 0; m_Command[0] = 0; m_nParam = 0; m_bAllowSelection = false; m_bHide = false; m_pLink = 0; m_nCameras = 0; m_pCameras = 0; }
    Focusable3DObj(Focusable3DObj &other);
    virtual ~Focusable3DObj() { EngFree(m_pCameras); }
    virtual unsigned int GetClassID() { return FOCUSABLE3DOBJ_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FOCUSABLE3DOBJ_CLASSID || sRenderController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b);
    virtual float HitTest(sCamera *cam, float *pt, bool draw);   // 16: pt (pixels) -> face uv; 10 * ray t
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) Focusable3DObj(*this); }
};

class Focusable3DObjClass : public CRuntimeProps
{
public:
    Focusable3DObjClass();
    virtual unsigned int GetClassID() { return FOCUSABLE3DOBJ_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
//
//
//
    { return new(__FILE__, __LINE__) Focusable3DObj(list); }
};

#endif // SH3CONTROLLERS_FOCUSABLE3DOBJ_H
