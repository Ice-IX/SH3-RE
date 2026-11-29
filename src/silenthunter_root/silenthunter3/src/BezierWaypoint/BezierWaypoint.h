// BezierWaypoint.h - interface of BezierWaypoint.act (bezierwaypoint\BezierWaypoint.h).  The layout is
// tight on purpose: CBezierWPProps::CreateInstance must stay on line 80 (__LINE__ in the binary).
#ifndef BEZIERWAYPOINT_H
#define BEZIERWAYPOINT_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#ifdef BEZIERWAYPOINT_EXPORTS
#define BEZIERWAYPOINT_API __declspec(dllexport)
#else
#define BEZIERWAYPOINT_API __declspec(dllimport)
#endif
#define BEZIERWP_CLASSID    0xfa477ef7      // GetClassID of the controller and of its runtime class
#define BEZIERWP_INTERFACE  0xdbcd5934      // BezierWP::Message(BEZIERWP_INTERFACE) -> IBezierWaypoint *
KERNEL_API inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }  // exported by Kernel.dll; clients only inline it
struct BEZIERWAYPOINT_API sBezier    // cubic curve, per axis p(t) = z t^3 + y t^2 + x t + w (GetBezierCoefs)
{   ENG_NO_IMPLICIT_MOVE(sBezier)    // VS2022: no exported move members (Kernel.h)
    Quat  coefs[3];                 // +0x04  x, y, z axis polynomials: w + x t + y t^2 + z t^3
    float length;                   // +0x34  GetLength cache (Init clears it)
    sBezier();
    virtual void Init(float (&p0)[3], float (&p1)[3], float (&t0)[3], float (&t1)[3])
    {   // curve from p0 (t = 0) to p1 (t = 1) with end tangents t0, t1
        length = 0;
        for (int i = 0; i < 3; i++)
            GetBezierCoefs(coefs[i], p0[i], p1[i], t0[i], t1[i]);
    }
    virtual void GetPoint(float (&p)[3], float t);
    virtual void GetTangent(float (&p)[3], float t);
    virtual void Draw(sCamera *cam, unsigned int color)
    {   // 20 segments, points transformed into camera space
        float p[3];
        GetPoint(p, 0);
        VectorInverseTransform(p, cam->world, p);
        cam->MoveTo3D(p, color);
        for (float t = 0.05f; t < 1.0f; t += 0.05f) {
            GetPoint(p, t);
            VectorInverseTransform(p, cam->world, p);
            cam->LineTo3D(p, 0u);
        }
        GetPoint(p, 1.0f);
        VectorInverseTransform(p, cam->world, p);
        cam->LineTo3D(p, 0u);
    }
    virtual float GetLength(float step);    // polyline approximation with parameter step `step`, cached
};
struct BezierWP;
struct IBezierWaypoint              // what a waypoint offers the path code (Message(BEZIERWP_INTERFACE)); slot order is the binary's
{
    virtual float GetSpeed() = 0; virtual void SetSpeed(float speed) = 0; virtual int IsLinInterpSpeed() = 0;
    virtual void SetLinInterpSpeed(bool on) = 0; virtual IBezierWaypoint *GetNext() = 0; virtual unsigned int *GetLink() = 0;
    virtual sBezier *GetBezier() = 0; virtual sBezier *UpdateBezier(bool recurse) = 0; virtual float GetWaitTime() = 0;
    virtual void SetTangent(float (&t)[3]) = 0; virtual float *GetTangent() = 0; virtual void SetLink(unsigned int *id, BezierWP *from) = 0;
    virtual void ClearLink() = 0; virtual int GetEventCount() = 0; virtual float GetEventCoef(int i) = 0;
    virtual char *GetEventName(int i) = 0; virtual char *GetName() = 0; virtual void Draw(sCamera *cam) = 0;
};
struct sBezierEvent { char *name; float coef; };    // "Events": morph set name, coefficient 0..1
struct BezierWP : public sController, public IBezierWaypoint    // the controller; target = the waypoint object
{
    sObject *m_pRoot; unsigned int m_Link[2]; float m_fSpeed; float m_fWaitTime;    // +0x44 +0x48 +0x50 +0x54  search root for the link; next waypoint's object ID (0,0 = none); Speed (default 10, unit not established); WaitTime
    float m_Tangent[3]; int m_nFlags; bool m_bComputed; unsigned char m_bDrawn;     // +0x58 +0x64 +0x68 +0x69  tangent in the parent's frame (0 = automatic); Flags bit 0 LinInterpSpeed; curve valid this frame; DrawPath parity flag
    sBezier *m_pBezier; BezierWP *m_pNext; bool m_bInit; sBezierEvent *m_pEvents; int m_nEvents;   // +0x6C .. +0x7C  curve to m_pNext; resolved next waypoint; first Action done; "Events" list
    BezierWP(sRuntimeInstance **list, sObject *root);
    virtual ~BezierWP();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID) { return classID == BEZIERWP_CLASSID || sController::IsKindOf(classID); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2); virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size); virtual char *GetData(int what, int *size); virtual void Action(float dt);
    virtual void Assign(void *t, bool *a, bool *b) { if (t) sController::Assign(t, a, b); }
    void DrawPath(sCamera *cam, unsigned char on);
    static sObject *FindInHierarchy(sObject *obj, unsigned int id0, unsigned int id1, bool recurse);
    virtual float GetSpeed(); virtual void SetSpeed(float speed); virtual int IsLinInterpSpeed(); virtual void SetLinInterpSpeed(bool on);
    virtual IBezierWaypoint *GetNext(); virtual unsigned int *GetLink(); virtual sBezier *GetBezier(); virtual sBezier *UpdateBezier(bool recurse);
    virtual float GetWaitTime(); virtual void SetTangent(float (&t)[3]); virtual float *GetTangent(); virtual void SetLink(unsigned int *id, BezierWP *from);
    virtual void ClearLink(); virtual int GetEventCount(); virtual float GetEventCoef(int i); virtual char *GetEventName(int i);
    virtual char *GetName(); virtual void Draw(sCamera *cam);
};
ENG_ASSERT_SIZE(BezierWP, 0x80);
class CBezierWPProps : public CRuntimeProps     // the runtime class "BezierWP" (property.dll member description)
{   public:
    CBezierWPProps(char *name); virtual unsigned int GetClassID() { return BEZIERWP_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1) { return new(__FILE__, __LINE__) BezierWP(list, (sObject *)id0); }
};
extern CBezierWPProps BezierWPProps;
#endif // BEZIERWAYPOINT_H
