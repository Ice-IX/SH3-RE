// AxisRotation.h - rotates its object around one of its local axes, driven by the camera keys
// (original name and directory: __FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\
// camera\camerabehavior\AxisRotation.h"; EngAlloc lines 26 (Clone) and 54 (CreateInstance) must stay).
#ifndef CAMERABEHAVIOR_AXISROTATION_H
#define CAMERABEHAVIOR_AXISROTATION_H
#include "CBCommon.h"

#define AXISROTATION_CLASSID     0x3AE193F4
#define AXISROTATION_CFG_CLASSID 0xC13FB813

class CAxisRotation : public sController
{
public:
    CAxisRotation(sRuntimeInstance **list, sObject *owner = 0);
    CAxisRotation(CAxisRotation &other);
    virtual ~CAxisRotation() {}
    virtual unsigned int GetClassID() { return AXISROTATION_CLASSID; }
    virtual bool IsKindOf(unsigned int id);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
    virtual char *GetData(int what, int *size);
    virtual void Action(float dt);
    virtual void Reset();
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CAxisRotation(*this); }

    float        m_fCurSpeed;       // +0x40  current angular speed (inertia)
    float        m_fSpeed;          // +0x44  "RotationSpeed" [deg/s]
    float        m_fInertia;        // +0x48  "RotationInertia"
    float        m_fRadius;         // +0x4C  "Radius" [0.1 m]
    float        m_fMin;            // +0x50  "Angles" Min [deg]
    float        m_fMax;            // +0x54  "Angles" Max [deg]
    unsigned int m_nAxe;            // +0x58  "Axe" (X=0, Y=1, Z=2)
    float        m_vInput[3];       // +0x5C  key input per axis
    char         _unk_0x68[0x18];   // +0x68
    Transform3D  m_Tr;              // +0x80  the object's transform at the first Action
    float        m_fAngle;          // +0xB4
    float        m_vOffset[3];      // +0xB8  centre offset applied for Radius
    bool         m_bInit;           // +0xC4
};

class CRuntimeAxisRotation : public CRuntimeProps
{
public:
    CRuntimeAxisRotation();
    virtual unsigned int GetClassID() { return AXISROTATION_CLASSID; }
    // Properties (AxisRotation.cpp): RotationSpeed [deg/s], RotationInertia (lag time
    // constant, s), Radius, Angles Min/Max [deg] ([0, 0]: unrestricted), Axe.
    // AxisRotationCfg below is the matching configurator controller (TRuntime.H): it applies
    // its own AxisRotation parameters to the n-th AxisRotation instance at run time.
    // (These lines also keep CreateInstance's EngAlloc on its original line, 54.)
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CAxisRotation(list, (sObject *)id0); }
};

typedef TConfiguratorCtl<CAxisRotation, (int)AXISROTATION_CFG_CLASSID, CRuntimeAxisRotation> AxisRotationCfg;
// C++: an explicit specialization of a static data member without an initializer only declares it (VC7.1 took
// AxisRotation.cpp's rtClass line as the definition).  An initializer on that same line keeps its EngAlloc lines.
#if _MSC_VER >= 1900
#define AXISROTATION_RTCLASS_INIT {}
#else
#define AXISROTATION_RTCLASS_INIT
#endif

#endif // CAMERABEHAVIOR_AXISROTATION_H
