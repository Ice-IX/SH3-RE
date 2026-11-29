// SH3CtlCommon.h - declarations shared by the SH3Controllers.act translation units (name not
// attested: it has no __FILE__ and no EngAlloc).  re/docs/sh3controllers.md.
#ifndef SH3CONTROLLERS_SH3CTLCOMMON_H
#define SH3CONTROLLERS_SH3CTLCOMMON_H
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../property/property.h"

#define FLD(type, p, ofs) (*(type *)((char *)(p) + (ofs)))

// out = tr * v (cdecl, 0x10003790; defined in an earlier TU, as in CameraBehavior.act's
// AxisRender.cpp; name not attested)
void TransformPoint(float *out, Transform3D *tr, float *v);

// FITTED view of a cannon's gun controller (class 0x3657B05F, defined outside this plugin), as
// AimCannon and MoveCannon use it: +0x84 a controller whose target is the barrel object, +0x130
// flags, slots 31/32 set the two angles.  Never instantiated.
#define CANNONGUN_CLASSID 0x3657B05F
class CannonGunCtl : public sController
{
public:
    virtual void _v14() = 0; virtual void _v15() = 0; virtual void _v16() = 0; virtual void _v17() = 0;
    virtual void _v18() = 0; virtual void _v19() = 0; virtual void _v20() = 0; virtual void _v21() = 0;
    virtual void _v22() = 0; virtual void _v23() = 0; virtual void _v24() = 0; virtual void _v25() = 0;
    virtual void _v26() = 0; virtual void _v27() = 0; virtual void _v28() = 0; virtual void _v29() = 0;
    virtual void _v30() = 0;
    virtual void SetBearing(float a) = 0;      // 31
    virtual void SetElevation(float a) = 0;    // 32
};

// The sea object (class 0x775ABC28, another plugin) that Flag and FloatingObject are created for,
// and the FITTED view of its wave field at +0x2A8 (slot 17 returns the height at x, z).
#define SEA_CLASSID      0x775ABC28
#define SEA_WAVES_OFFSET 0x2A8
struct WaveField
{
    virtual void _v00() = 0; virtual void _v01() = 0; virtual void _v02() = 0; virtual void _v03() = 0;
    virtual void _v04() = 0; virtual void _v05() = 0; virtual void _v06() = 0; virtual void _v07() = 0;
    virtual void _v08() = 0; virtual void _v09() = 0; virtual void _v10() = 0; virtual void _v11() = 0;
    virtual void _v12() = 0; virtual void _v13() = 0; virtual void _v14() = 0; virtual void _v15() = 0;
    virtual void _v16() = 0;
    virtual float GetHeight(float x, float z) = 0;     // 17
};

// FITTED: gives CInstanceProp properties their local vtable copy (or CInstanceProp had an in-class
// constructor in the client view, as CCopyProp); used by EffectChoices, Focusable3DObj, ...
class EffInstanceProp : public CInstanceProp
{
public:
    __forceinline EffInstanceProp(char *name, char *typeName, char *comment, void *offset, sRuntimeInstance **list,
                    void (*resolved)(sRuntimeInstance *, sRuntimeInstance **), CRuntimeProp *child, CProperty *next)
        : CInstanceProp(name, typeName, comment, offset, list, resolved, child, next) {}
};

// FITTED (not attested): trivial subclasses whose inline constructors give `new sGeometry(list)` and
// `new sMaterial(...)` the original's local vtable copies (0x100156e0 / 0x100156b4; their `??_G`s
// 0x10003240 / 0x10003220, emitted by BirdCtrl, call the imported destructors), as EffInstanceProp does.
class LocalGeometry : public sGeometry
{
public:
    __forceinline LocalGeometry(sRuntimeInstance **list) : sGeometry(list) {}   // FITTED __forceinline
};
class LocalMaterial : public sMaterial
{
public:
    __forceinline LocalMaterial(unsigned int c, unsigned int a, float f0, float f1, float f2, unsigned int u, sTexture *t, sRuntimeInstance **list)
        : sMaterial(c, a, f0, f1, f2, u, t, list) {}   // FITTED __forceinline
};

// The watch interface of WatchMan/WatchOfficer (their second base, at +0x40); the slot names come
// from the state machine actions (SM_WatchMan.cpp).  Header not attested.
class IWatchMan
{
public:
    virtual void SetSector(float from, float to) = 0;       // 0 "SetSector"
    virtual void GetSector(float *from, float *to) = 0;     // 1
    virtual void StartRotate(float speed, bool b) = 0;      // 2 "StartRotate"
    virtual void StopRotate() = 0;                          // 3 "StopRotate"
    virtual void RotateToTarget() = 0;                      // 4 "RotateToTarget"
    virtual void RotateToRest() = 0;                        // 5 "RotateToRest"
    virtual bool IsAtMargin() = 0;                          // 6 "IsAtMargin"
    virtual bool IsWatchActive() = 0;                       // 7 "IsWatchActive"
};
#define WATCHMAN_IFACE(inst) ((IWatchMan *)((char *)(inst) + 0x40))

// The TUs' `template <> X::rtClass SH3CTL_RTCLASS_INIT;` lines (EngAlloc __LINE__s follow, so the line stays one
// line): VS2022 needs the initializer to make the explicit specialization a definition; VC7.1 took it as one.
#if _MSC_VER >= 1900
#define SH3CTL_RTCLASS_INIT {}
#else
#define SH3CTL_RTCLASS_INIT
#endif

#endif // SH3CONTROLLERS_SH3CTLCOMMON_H
