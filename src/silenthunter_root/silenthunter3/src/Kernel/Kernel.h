// Kernel.h - public interface of Kernel.dll (the 3D engine kernel: runtime objects, scene graph, cameras,
// materials, controllers, textures). Reconstructed from the Kernel.dll export table (637 exports), its vtables and
// constructors, and from the way sh3.exe uses it (../ENGINE_HEADERS.md). Every class in this DLL is imported by
// sh3.exe through __declspec(dllimport) (all non-virtual imports are called as `call [__imp_X]`; the jmp thunks only
// come from the vtables of sh3.exe classes that derive from engine classes). Original header name unknown (Kernel.dll
// sources: Object.cpp, Load.cpp, OTLENG_dx.CPP, TEXMGR_dx.CPP, tga.cpp).  (The lines up to 39 are packed: see 28.)
#ifndef KERNEL_KERNEL_H
#define KERNEL_KERNEL_H
#if _MSC_VER > 1000
#pragma once
#endif
// KERNEL_API may be predefined (empty) by a test build that links the client view against stand-ins (src/tests/menubase).
#ifndef KERNEL_API
#ifdef KERNEL_EXPORTS
#define KERNEL_API __declspec(dllexport)
#else
#define KERNEL_API __declspec(dllimport)
#endif
#endif
// Compile-time size/offset check usable by VC7.1 (no static_assert).
#ifndef ENG_STATIC_ASSERT
#define ENG_CAT2_(a, b) a##b
#define ENG_CAT_(a, b) ENG_CAT2_(a, b)
#define ENG_STATIC_ASSERT(cond) typedef char ENG_CAT_(eng_static_assert_, __LINE__)[(cond) ? 1 : -1]
#define ENG_ASSERT_SIZE(type, size) ENG_STATIC_ASSERT(sizeof(type) == (size))
#define ENG_ASSERT_OFFSET(type, member, off) ENG_STATIC_ASSERT(offsetof(type, member) == (off))
#endif
// ENG_NO_IMPLICIT_MOVE(T), in a public part of an exported class: under VS2022 a class with no user-declared copy or
// destructor gets implicit move members, which dllexport exports (new names that move every later ordinal; the export
// table stays v2.0's: STAGE3A_WORKPLAN WP3/WP4). Its defaulted copy assignment suppresses them (an rvalue is copied, as
// under VC7.1; the same exported ??4). Empty for VC7.1. Repeated in each header: a VC7.1 #include takes a $L number.
#ifndef ENG_NO_IMPLICIT_MOVE
#if defined(_MSC_VER) && _MSC_VER >= 1900
#define ENG_NO_IMPLICIT_MOVE(T) T &operator=(const T &) = default;
#else
#define ENG_NO_IMPLICIT_MOVE(T)
#endif
#endif
#include <stddef.h>
#ifdef KERNEL_EXPORTS
#include <string.h>     // DLL view: strcmp/memset in header-inline bodies (intrinsics under /O2)
#include <math.h>       // DLL view: fabs in sConicLight's constructor
#endif
// KERNEL_D3D (Kernel's build.json only): the DLL build proper, with the DirectX 9.0a headers.
// Other KERNEL_EXPORTS builds (src/tests/menubase's engine stubs) have no D3D include path.
#if defined(KERNEL_EXPORTS) && defined(KERNEL_D3D)
#include <d3d9.h>       // DLL view: sOcclusionQuery's header-inline constructor/destructor
#endif

struct _iobuf;   // FILE

// ---------------------------------------------------------------------------
// Forward declarations (struct/class keyword matters for name decoration)
// ---------------------------------------------------------------------------
struct sVirtual;
struct sAutoList;
struct sRuntimeClass;
struct sRuntimeInstance;
struct sRefTarget;
struct sObject;
struct sGeometry;
struct sPointSpriteGeometry;
struct sMaterial;
struct sTexture;
struct sTextureManager;
struct sCamera;
struct sController;
struct sKeyController;
struct sRenderController;
struct sSector;
struct sSectorAlignedBox;
struct sVisSector;
struct sLight;
struct sPixelShader;
struct sVertexProgram;
struct sOcclusionQuery;
struct sAutoPointer;
struct sBind;
struct sPoint;
#ifndef KERNEL_EXPORTS
struct KERNEL_API sRayTracingParams;   // (dll-interface: avoids C4251 on sObject::rtp)
#else
struct sRayTracingParams;   // DLL view: not exported (the DLL has no sRayTracingParams::operator=)
#endif
struct sInput;
struct Transform3D;
struct Quat;
struct gliGenericImage;
class cAnswer;
class cEngAnswer;
class cServer;

// ---------------------------------------------------------------------------
// Enumerations used in exported signatures.  The enumerator values are not
// recoverable from the export table; only the names of the types are exact.
// Placeholder enumerators are prefixed with the type name.
// ---------------------------------------------------------------------------
enum AxisMode { AxisMode_0 };
enum RuntimeCategory { RuntimeCategory_0 };
enum TexGenMode { TexGenMode_0 };
enum PixelShaderMode { PixelShaderMode_0 };
enum VParamClass { VParamClass_0 };
enum VParamType { VParamType_0 };
enum Func { Func_0 };
enum BlendFunc { BlendFunc_0 };
enum BlendEquation { BlendEquation_0 };
enum RenderMode { RenderMode_0 };
enum StencilOp { StencilOp_0 };
enum MatFlag { MatFlag_0 };
enum TexFormat { TexFormat_0 };
enum DataFormat { DataFormat_0 };
enum TexType { TexType_0 };
enum PixelFormat { PixelFormat_0, PixelFormat_RGB = 9 };     // 9: 3 bytes/pixel (sh3.exe screenshots)
enum DataType { DataType_0, DataType_UnsignedByte = 1 };
enum RGBAFunc { RGBAFunc_0 };
enum RGBASource { RGBASource_0 };
enum RGBAOp { RGBAOp_0 };
enum RGBAScale { RGBAScale_0 };
enum LightParam { LightParam_0 };
enum EngineCaps { EngineCaps_0 };
enum SwapTgt { SwapTgt_0 };
enum SwapSrc { SwapSrc_0 };
enum GetMatrixMode { GetMatrixMode_0 };

// ---------------------------------------------------------------------------
// Math types
// ---------------------------------------------------------------------------

// 4 floats; used both as a quaternion and as an RGBA colour.
struct Quat
{
    float x, y, z, w;
};
ENG_ASSERT_SIZE(Quat, 0x10);

// Vertex of a 2D/3D primitive (sCamera::DrawPrimitive takes a NULL-terminated sPoint* list).
// 0x3c bytes: DrawLib's CDrawingPrimitive copies them with 15-dword `rep movsd`.  Field meanings
// beyond x/y/z are guesses from the default vertex of CDrawingPrimitive::SetPoints.
// (Was defined in DrawLib/DrawingObjects.h and privately in game TUs; Kernel owns the type.)
#define KERNEL_SPOINT_DEFINED
struct sPoint
{
    float x, y, z;               // +0x00
    float r, g, b, a;            // +0x0C  1,1,1,1
    float u, v;                  // +0x1C  0,0
    float su, sv;                // +0x24  1,1
    float _unk_0x2c[4];          // +0x2C  0
};
ENG_ASSERT_SIZE(sPoint, 0x3C);

// 3x3 rotation + translation + "dirty"/identity flag.  Size 0x34
// (sObject embeds two of them at +0x38 and +0x6c).
struct KERNEL_API Transform3D
{ ENG_NO_IMPLICIT_MOVE(Transform3D)
    float m[3][3];      // +0x00  rotation (Init(true,..) loads identity)
    float t[3];         // +0x24  translation (Init(..,true) zeroes it)
    bool  flag;         // +0x30  cleared by the constructor
#ifndef KERNEL_EXPORTS
    char  _pad_0x31[3];
#endif
    // DLL view: implicit padding.  A char array makes every local Transform3D a /GS buffer,
    // and Kernel's Transform3D::Rotate (0x1000a320) has no security cookie.

#if !defined(KERNEL_EXPORTS) && !defined(KERNEL_NO_CLIENT_INLINE_BODIES)
    // Never register-cached in sh3.exe (scan_impsym.py: 0 caching functions; 0x5022c0 calls
    // [__imp_] twice): in-class noinline body, codegen-recipes.md item 1.  Body = Kernel's
    // 0x100010b0 (its `default constructor closure' 0x10001110 is the body with init=false).
    // KERNEL_NO_CLIENT_INLINE_BODIES (SimData's StdAfx.h): an inline body in a precompiled
    // header ahead of the TU's dllexport classes moves their ??_E to the object ends
    // (cl-emission-order.md, SimData findings); SimData.dll never constructs a Transform3D.
    __declspec(noinline) Transform3D(bool init = false) { flag = false; if (init) Init(true, true); }
#elif defined(KERNEL_EXPORTS)
    // DLL view: header inlines of the first object (0x100010b0 ctor, 0x100010d0 GetColumn,
    // 0x100010f0 implicit operator=, 0x10001110 `default constructor closure')
    Transform3D(bool init = false) { flag = false; if (init) Init(true, true); }
#else
    Transform3D(bool init = false);   // `default constructor closure' passes false
#endif
    void Init(bool rotation, bool translation);
#ifdef KERNEL_EXPORTS
    void GetColumn(float (&v)[3], int col) { v[0] = m[0][col]; v[1] = m[1][col]; v[2] = m[2][col]; }
#else
    void GetColumn(float (&v)[3], int col);
#endif
    void Rotate(unsigned int axis, float angle, int mode);
    void ToRadAngles(float (&angles)[3], AxisMode mode);
    void SetRotation(float a, float b, float c, AxisMode mode);
    void Inverse(Transform3D &out);
};
ENG_ASSERT_SIZE(Transform3D, 0x34);

// ---------------------------------------------------------------------------
// Free functions
// ---------------------------------------------------------------------------
KERNEL_API void *EngAlloc(unsigned int size, char const *file, int line);
KERNEL_API void EngFree(void *p);

#ifdef KERNEL_EXPORTS
KERNEL_API void *operator new(unsigned int size, char const *file, int line);
KERNEL_API void *operator new[](unsigned int size, char const *file, int line);
// The DLL's scalar delete: every `delete` calls 0x10001000 out of line.  The original's
// out-of-line ??3 has EngFree inlined, so it is byte-identical to EngFree and ICF folds it
// there (d3dx9.lib's own delete calls land on 0x10001000 too).  FITTED: noinline stands in
// for LTCG's decision not to inline it; the earlier inline_depth(0) form left a 0x10
// `jmp EngFree` copy at 0x10001120 for d3dx9.lib (kernel.md, Fitted table).
// operator delete[] is a real function of the first object (0x10001060, EngFree inlined,
// pointer in esi; see Kernel.cpp).  It must be declared here: without a declaration in
// scope, cl 13.10's ??_E call the scalar operator delete on the vector path as well.
__declspec(noinline) inline void __cdecl operator delete(void *p) { EngFree(p); }
void __cdecl operator delete[](void *p);
#elif !defined(KERNEL_DEFER_OPERATORS)
// sh3.exe imports no operator new/delete at all: every `new` in it is an inline
// call EngAlloc(size, 0, 0) (or EngAlloc(size, __FILE__, __LINE__) for the
// placement form) and every `delete` is EngFree().  The inline definitions are in
// EngOperators.h; a client that defines KERNEL_DEFER_OPERATORS includes it itself
// after its class definitions (see EngOperators.h: placement of ??_G/??_E).
#include "EngOperators.h"
#endif

KERNEL_API void MatrixTranspose(float (&)[3][3]);
KERNEL_API void MatrixProduct(float (&)[3][3], float (&)[3][3], float (&)[3][3]);
KERNEL_API void MatrixProductWithTranspose(float (&)[3][3], float (&)[3][3], float (&)[3][3]);
KERNEL_API void GetMatrix(float (&)[3][3], float (&)[3], float (&)[3], GetMatrixMode);
KERNEL_API void VectorInverseRotate(float (&)[3], float (&)[3][3], float (&)[3]);
KERNEL_API void VectorInverseTransform(float (&)[3], Transform3D &, float (&)[3]);
KERNEL_API void VectorialProduct(float (&)[3], float (&)[3], float (&)[3]);
KERNEL_API float Normalize(float (&)[3], float (&)[3]);
KERNEL_API void FastNormalize(float (&)[3], float (&)[3]);
KERNEL_API void GetNormalVector(float (&)[3], float (&)[3]);
KERNEL_API void ColorToVector(unsigned int color, float (&)[3], bool);
KERNEL_API void ColorToQuat(unsigned int color, Quat &, bool);
KERNEL_API unsigned int QuatToColor(Quat &);
KERNEL_API int PointInsideTriangleQuad(float (&)[3], float (&)[3], float (&)[3], float (&)[3], float (&)[3], float (*)[3]);
KERNEL_API int PointInsideExtendedTriangleQuad(float (&)[3], float (&)[3], float (&)[3], float (&)[3], float (&)[3], float, float (*)[3]);
KERNEL_API bool PointInsideEqPolygon(float (*)[3], int, float *, float);
KERNEL_API bool PointInsideEqPolyhedron(Quat *, int, float (&)[3], float);
KERNEL_API float PointProjectionOnLine(float (&)[3], float (&)[3], float (&)[3], bool);
KERNEL_API void GetReflexionTransform(Quat &, Transform3D &);
KERNEL_API void Reflect(float (&)[3], float (&)[3], float (&)[3]);
KERNEL_API void GetLineFrom2Points(float (&)[3], float (&)[3], float (&)[3]);
KERNEL_API void ComputeFaceNormal(Quat &, float (&)[3], float (&)[3], float (&)[3], bool);
KERNEL_API void QuatToMatrix(Quat &, float (&)[3][3]);
KERNEL_API void QuatToVersorAngle(Quat &, Quat &);
KERNEL_API void VersorAngleToQuat(Quat &, Quat &);
KERNEL_API void QuatProduct(Quat &, Quat &, Quat &);
KERNEL_API void MatrixToQuat(float (&)[3][3], Quat &);
KERNEL_API void GetBezierCoefs(Quat &, float, float, float, float);
KERNEL_API float GetDefBezierTangents(float *, int, int, int, float *);
KERNEL_API void copyoverlap(void *, void *, int);
KERNEL_API void shiftright(unsigned int *, int);
KERNEL_API void RandomSeed(unsigned int);
KERNEL_API unsigned int Random32();
KERNEL_API unsigned int dwrev(unsigned int);
KERNEL_API unsigned short wrev(unsigned short);
KERNEL_API float fastsin(float);
KERNEL_API float fastcos(float);
KERNEL_API sRuntimeInstance *GlobalFind(unsigned int *id);
KERNEL_API unsigned int BufferSwap();
KERNEL_API int SetAntiAliasing(unsigned char, bool);
KERNEL_API bool Init3DEngine(int width, int height, int bpp, bool fullscreen, int, bool, unsigned int);
KERNEL_API void Close3DEngine();
KERNEL_API unsigned int GetEngineCaps(EngineCaps);
KERNEL_API void SetViewport(int, int);
KERNEL_API void GetViewport(int &, int &);
KERNEL_API void SetSwapInterval(int);
KERNEL_API void SetSwapTarget(SwapTgt, int, int, int, int);
KERNEL_API void SetSwapSource(SwapSrc, int, int, int, int);
KERNEL_API void ActivateMaterial(sMaterial *, bool);
KERNEL_API void GetScreenPixels(int, int, int, int, void *, PixelFormat *, DataType *);
KERNEL_API gliGenericImage *gliReadTGA(char *);

extern KERNEL_API void (__cdecl *WriteMessage)(char *);
extern KERNEL_API int allocsize;

// ---------------------------------------------------------------------------
// sVirtual - root of the engine object hierarchy.
// vtable: [0] ~sVirtual [1] GetClassID [2] IsKindOf [3] Message
// ---------------------------------------------------------------------------
struct KERNEL_API sVirtual
{
#ifndef KERNEL_EXPORTS
    // never-inlined in-class bodies => called through [__imp_] at every site, as in
    // sh3.exe (re/docs/codegen-recipes.md, item 1)
    __declspec(noinline) virtual ~sVirtual() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);

    __declspec(noinline) sVirtual() {}
#else
    // DLL view: the members Kernel.dll's first object emits as header inlines
    // (0x10001270-0x10001930; class IDs: sVirtual 1, sAutoList 2, sRuntimeClass 3,
    // sRuntimeInstance 4, sRefTarget 5, sController 0x11, sAssocTable 0x20).
    virtual ~sVirtual() {}
    virtual unsigned int GetClassID() { return 1; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 1; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2) { return 0; }

    sVirtual() {}
#endif
};
ENG_ASSERT_SIZE(sVirtual, 0x4);

// ---------------------------------------------------------------------------
// sAutoList - intrusive doubly linked list node (next + address of the link
// that points to us).
// vtable: + [4] SweepSubObjects
// ---------------------------------------------------------------------------
struct KERNEL_API sAutoList : public sVirtual
{
    sAutoList  *next;      // +0x04
    sAutoList **pprev;     // +0x08  address of the pointer that links to us

#ifndef KERNEL_EXPORTS
    // never register-cached in sh3.exe (scan_impsym.py: 0 of 15 calling functions; e.g. the
    // 600-element loop in ~CGameInfo 0x4e4460 calls [__imp_] each time): codegen-recipes item 1
    __declspec(noinline) virtual ~sAutoList() { Remove(); }
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sAutoList *SweepSubObjects(sVirtual *finder, unsigned int flags);

    sAutoList(sAutoList **list);
    // in-class noinline body: sh3.exe never register-caches __imp_Link (codegen-recipes.md item 1)
    __declspec(noinline) void Link(sAutoList **list) { next = *list; if (next) next->pprev = &next; pprev = list; *list = this; }
#else
    virtual ~sAutoList() { Remove(); }
    virtual unsigned int GetClassID() { return 2; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 2 || sVirtual::IsKindOf(classID); }
    virtual sAutoList *SweepSubObjects(sVirtual *finder, unsigned int flags) { return 0; }

    sAutoList(sAutoList **list);
    void Link(sAutoList **list);
#endif
    void Remove();
    sAutoList *Sweep(sVirtual *finder, unsigned int flags);
};
ENG_ASSERT_SIZE(sAutoList, 0xC);

// ---------------------------------------------------------------------------
// sRuntimeClass - class factory/registry entry (one static instance per class).
// vtable: + [5] Create (pure) [6] GetInfo [7] Load [8] GetData
// ---------------------------------------------------------------------------
struct KERNEL_API sRuntimeClass : public sAutoList
{
    char           *name;      // +0x0C
    unsigned short  version;   // +0x10
    unsigned short  category;  // +0x12  RuntimeCategory

#ifndef KERNEL_EXPORTS
    // never register-cached by clients (property.dll ??_ECRuntimeProps 0x100028f0 calls
    // [__imp_??1sRuntimeClass] at each site): codegen-recipes item 1
    __declspec(noinline) virtual ~sRuntimeClass() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
#else
    virtual ~sRuntimeClass() {}
    virtual unsigned int GetClassID() { return 3; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 3 || sAutoList::IsKindOf(classID); }
#endif
    // slot 5: pure in Kernel; overridden by every concrete runtime class.
    // Signature not exported (name chosen; argument list from Create()).
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1) = 0;
#ifndef KERNEL_EXPORTS
    virtual char *GetInfo();
    virtual int Load(sRuntimeInstance *inst, char *data, int size);
    virtual char *GetData(sRuntimeInstance *inst, int what, int *size);
#else
    virtual char *GetInfo() { return 0; }
    virtual int Load(sRuntimeInstance *inst, char *data, int size) { return 0; }
    virtual char *GetData(sRuntimeInstance *inst, int what, int *size) { return 0; }
#endif

    sRuntimeClass(char *name, unsigned short version, RuntimeCategory category);
    static sRuntimeClass *__cdecl GetRuntimeClass(char *name);
    static sRuntimeInstance *__cdecl Create(char *name, sRuntimeInstance **list, unsigned int id0, unsigned int id1);

    static sRuntimeClass *list;
};
ENG_ASSERT_SIZE(sRuntimeClass, 0x14);

// ---------------------------------------------------------------------------
// sRuntimeInstance - object created through an sRuntimeClass, with a 64-bit ID.
// vtable: + [5] Clone [6] GetRuntimeClass [7] Load [8] GetData
// ---------------------------------------------------------------------------
struct KERNEL_API sRuntimeInstance : public sAutoList
{
    unsigned int ID[2];        // +0x0C  ID[0] copied on clone, ID[1] re-randomised
    sBind       *bindings;     // +0x14  in Kernel: the sHashTable entry that indexes this instance
                               //        (deleted with it); sAutoPointer stores its target here

    virtual ~sRuntimeInstance();
#ifndef KERNEL_EXPORTS
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
    virtual char *GetData(int what, int *size);
#else
    virtual unsigned int GetClassID() { return 4; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 4 || sAutoList::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return 0; }
    virtual sRuntimeClass *GetRuntimeClass() { return 0; }
    virtual int Load(char *data, int size)
    {
        if (GetRuntimeClass())
            return GetRuntimeClass()->Load(this, data, size);
        return 0;
    }
    virtual char *GetData(int what, int *size)
    {
        if (GetRuntimeClass())
            return GetRuntimeClass()->GetData(this, what, size);
        return 0;
    }
#endif

    sRuntimeInstance(sRuntimeInstance **list);
    sRuntimeInstance(sRuntimeInstance &other);

#ifndef KERNEL_EXPORTS
    sRuntimeInstance *FindBypID(unsigned int *id, unsigned char mode);
#else
    sRuntimeInstance *FindBypID(unsigned int *id, unsigned char mode) { return FindByID(id[0], id[1], mode); }
#endif
    sRuntimeInstance *FindByID(unsigned int id0, unsigned int id1, unsigned char mode);
    sRuntimeInstance *FindSubObjectByID(unsigned int id0, unsigned int id1, unsigned char mode);
    void Bind(unsigned int *id, sRuntimeInstance **target, sRuntimeInstance **owner, bool, void (__cdecl *callback)(sBind *), int);
    void DeleteBindings();
    static void __cdecl SolveLateBindings(bool);

    static sBind *bindlist;
    static sRuntimeInstance *globallist;
};
ENG_ASSERT_SIZE(sRuntimeInstance, 0x18);

// ---------------------------------------------------------------------------
// sRefTarget - named, reference-counted instance owning controllers.
// vtable: + [9] Action [10] DeleteMe
// ---------------------------------------------------------------------------
struct KERNEL_API sRefTarget : public sRuntimeInstance
{
    int          refcount;     // +0x18
    char        *name;         // +0x1C
    sRuntimeInstance *subObjects;  // +0x20  sAutoList chain of owned sub-objects (cloned)
    sController *controllers;  // +0x24  sAutoList chain; sRefTarget::Action (0x10018cf0) runs
                               //        the running ones; cloned with refcount++

    virtual ~sRefTarget();
#ifndef KERNEL_EXPORTS
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
#else
    virtual unsigned int GetClassID() { return 5; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 5 || sRuntimeInstance::IsKindOf(classID); }
#endif
    virtual sAutoList *SweepSubObjects(sVirtual *finder, unsigned int flags);
    virtual void Action(float dt);
#ifndef KERNEL_EXPORTS
    virtual void DeleteMe();
#else
    virtual void DeleteMe() { if (--refcount <= 0) delete this; }
#endif

    sRefTarget(sRuntimeInstance **list = 0);
    sRefTarget(sRefTarget &other);
#ifndef KERNEL_EXPORTS
    // exported (implicit in Kernel); CameraManager.act's implicit operator= calls [__imp_??4sRefTarget]
    // for its sAutoPointer members (the implicit sAutoPointer::operator= inlined)
    sRefTarget &operator=(const sRefTarget &other);
#endif

    sRefTarget *FindByName(char *name);
    static void __cdecl DeleteList(sRefTarget **list);
    static void __cdecl DeleteCtlList(sController **list);
};
ENG_ASSERT_SIZE(sRefTarget, 0x28);

// ---------------------------------------------------------------------------
// sObject - scene graph node.
// vtable: + [11] AddChild [12] RemoveChild [13] ComputeCurrentSector
//           [14] Render [15] AfterRender [16] HierarchySweep
// ---------------------------------------------------------------------------
struct KERNEL_API sObject : public sRefTarget
{
    sGeometry   *geometry;     // +0x28  (refcount incremented)
    sObject     *parent;       // +0x2C  set by parent->AddChild(this)
    sObject     *child;        // +0x30
    sObject     *sibling;      // +0x34
    Transform3D  local;        // +0x38
    Transform3D  world;        // +0x6C
    int          _unk_0xa0;    // +0xA0
    int          _unk_0xa4;    // +0xA4
    int          _unk_0xa8;    // +0xA8
    short        depth;        // +0xAC  parent->depth + 1
    unsigned char _unk_0xae;   // +0xAE
    bool         visible;      // +0xAF  =1 in ctor
    unsigned char _unk_0xb0;   // +0xB0
    unsigned char _unk_0xb1;   // +0xB1
#ifndef KERNEL_EXPORTS
    char         _pad_0xb2[2];
#endif
    // (DLL view: implicit padding; operator= 0x10002520 copies up to +0xB1)

    virtual ~sObject();
#ifndef KERNEL_EXPORTS
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
#else
    // DLL view: header inlines (first object 0x100024e0/0x100024f0; LTCG inlines IsKindOf
    // into the lights' IsKindOf)
    virtual unsigned int GetClassID() { return 8; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 8 || sRefTarget::IsKindOf(classID); }
#endif
    virtual sAutoList *SweepSubObjects(sVirtual *finder, unsigned int flags);
#ifndef KERNEL_EXPORTS
    virtual sRuntimeInstance *Clone();
#else
    // DLL view: header inline of the first object (0x100024a0)
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sObject(*this); }
#endif
    virtual int Load(char *data, int size);
    virtual void Action(float dt);
    virtual void AddChild(sObject *child);
    virtual void RemoveChild(sObject *child, bool, bool);
    virtual void ComputeCurrentSector(sObject *world);
    virtual bool Render(sCamera *cam, Transform3D *tr, bool);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool);
    virtual sObject *HierarchySweep(sVirtual *finder, unsigned int flags, int depth);

    sObject(sObject *parent, sGeometry *geom, sRuntimeInstance **list);
    sObject(sObject &other);

    void ChangeParent(sObject *newParent, bool);
    void RecCloneSubHierarchy(sObject *src);
    int RayIntersect(char);
    void UpdateMatrix(int);
    sRuntimeInstance *HFindByID(unsigned int id0, unsigned int id1, unsigned char mode, int depth);

    static unsigned int sFrame;
    static sRayTracingParams rtp;
    static sObject *globallist;
};
ENG_ASSERT_OFFSET(sObject, local, 0x38);
ENG_ASSERT_OFFSET(sObject, world, 0x6C);
ENG_ASSERT_OFFSET(sObject, depth, 0xAC);
ENG_ASSERT_SIZE(sObject, 0xB4);

// ---------------------------------------------------------------------------
// Sectors
// ---------------------------------------------------------------------------
struct KERNEL_API sSector : public sObject
{
    void *visibleSectors;      // +0xB4  (sVisSector list)

#ifndef KERNEL_EXPORTS
    virtual ~sSector();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual bool InSector(float (&pos)[3]);          // slot 17

    sSector(sObject *parent, sGeometry *geom, sRuntimeInstance **list);
    sSector(sSector &other);
#else
    // DLL view: header inlines of the first object (0x10002640-0x1000278f: ctor, GetClassID,
    // IsKindOf, InSector, the implicit copy ctor sSector(sSector &) and operator=, ??_E).
    // The first object therefore emits sSector's vftable and ??_E, not Object.cpp.
    sSector(sObject *parent, sGeometry *geom, sRuntimeInstance **list) : sObject(parent, geom, list)
    {
        visibleSectors = 0;
    }
    virtual ~sSector();
    virtual unsigned int GetClassID() { return 9; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 9 || sObject::IsKindOf(classID); }
    virtual bool InSector(float (&pos)[3]) { return false; }
#endif
    void AddVisibleSectorID(unsigned int *id, bool);
};
ENG_ASSERT_SIZE(sSector, 0xB8);

struct KERNEL_API sSectorAlignedBox : public sSector
{ ENG_NO_IMPLICIT_MOVE(sSectorAlignedBox)
#ifndef KERNEL_EXPORTS
    float bmin[3];             // +0xB8
    float bmax[3];             // +0xC4
#else
    // DLL view: one 24-byte member for the implicit copy ctor (0x100027f0 copies +0xB8..+0xCF
    // as one block).
    float box[2][3];           // +0xB8 min, +0xC4 max
#endif

    // Client view: no declared dtor (the implicit one).  sh3.exe imports no ??1sSectorAlignedBox
    // and CSceneSector's ??_G (0x4dab80) calls [__imp_??1sSector] directly with no vptr store;
    // a declared dtor gives call [__imp_??1sSectorAlignedBox] (also with a noinline in-class
    // body) and an inline {} body adds a store of the imported vftable.
#ifndef KERNEL_EXPORTS
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual bool InSector(float (&pos)[3]);

    sSectorAlignedBox(sObject *parent, sGeometry *geom, sRuntimeInstance **list);
    sSectorAlignedBox(sSectorAlignedBox &other);
#else
    // DLL view: header inlines of the first object (0x10002790-0x1000292f: GetClassID,
    // IsKindOf, the implicit dtor, copy ctor and operator=, ??_E).
    // The dtor is the implicit one (0x100027e0: jmp ~sSector, no vptr store).
    virtual unsigned int GetClassID() { return 0xa; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0xa || sSector::IsKindOf(classID); }
    virtual bool InSector(float (&pos)[3]);

    sSectorAlignedBox(sObject *parent, sGeometry *geom, sRuntimeInstance **list);
#endif
};
ENG_ASSERT_SIZE(sSectorAlignedBox, 0xD0);

struct KERNEL_API sVisSector
{ ENG_NO_IMPLICIT_MOVE(sVisSector)
#ifndef KERNEL_EXPORTS
    sVisSector(sSector *, sVisSector **);
#else
    // DLL view: a visible-sector list node (sSector::visibleSectors); the first object emits the
    // ctor (0x10002600) and the implicit operator= (0x10002620).
    sSector    *sector;     // +0x00
    sVisSector *next;       // +0x04

    sVisSector(sSector *s, sVisSector **list) { sector = s; next = *list; *list = this; }
#endif
};

// ---------------------------------------------------------------------------
// sGeometry
// vtable: sRefTarget + [11] CreateDrawList [12] UpdateDrawList
// ---------------------------------------------------------------------------
struct KERNEL_API sGeometry : public sRefTarget
{
    int    numVertices;        // +0x28
    int    numFaces;           // +0x2C  (<<4 bytes each)
    int    numTexCoords;       // +0x30
    int    numMaterials;       // +0x34
    float (*vertices)[3];      // +0x38
    float (*normals)[3];       // +0x3C
    int  (*faceIndices)[3];    // +0x40  3 vertex indices per face (ComputeNormals 0x1000d2d0;
                               //        sh3.exe's water allocates numFaces * 12 bytes)
    void  *faces;              // +0x44
    int    _unk_0x48;          // +0x48
    int    _unk_0x4c;          // +0x4C
    int    _unk_0x50;          // +0x50
    int    _unk_0x54;          // +0x54
    unsigned char *faceFlags;  // +0x58  one byte per face (sh3.exe's water: new + memset 0)
    sMaterial **materials;     // +0x5C
    void  *texCoords;          // +0x60
    void  *_unk_0x64;          // +0x64  4 bytes per vertex (sh3.exe's water allocates it)
    void  *_unk_0x68;          // +0x68  4 bytes per vertex (sh3.exe's water allocates it)
#ifndef KERNEL_EXPORTS
    char   _pad_0x6c[4];
#else
    void  *_unk_0x6c;          // +0x6C  (operator= 0x10002320 copies a dword)
#endif
    float  bboxMin[3];         // +0x70  ComputeBoundingBox (0x1000d110)
    float  bboxMax[3];         // +0x7C
    // (+0x88..+0x97: the DLL's operator= 0x10002320 copies them as one 16-byte block, i.e. a
    // Quat-like member; not reproduced)
    float  center[3];          // +0x88  bounding sphere centre (box centre)
    float  radius;             // +0x94  bounding sphere radius
    sGeometry *source;         // +0x98  geometry this one was cloned from
    int    _unk_0x9c;          // +0x9C
    int    _unk_0xa0;          // +0xA0
    unsigned char _unk_0xa4;   // +0xA4
    unsigned char _unk_0xa5;   // +0xA5
    unsigned char sharedFlags; // +0xA6
    char   _pad_0xa7[1];
    int    _unk_0xa8;          // +0xA8

    virtual ~sGeometry();
#ifndef KERNEL_EXPORTS
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone();
#else
    // DLL view: header inlines of the first object (0x100022a0-0x1000231f)
    virtual unsigned int GetClassID() { return 7; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 7 || sRefTarget::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sGeometry(*this); }
#endif
    virtual int Load(char *data, int size);
    virtual void CreateDrawList(bool, bool, bool, bool);
    virtual void UpdateDrawList(unsigned int, unsigned int, bool);

    sGeometry(sRuntimeInstance **list = 0);
    sGeometry(sGeometry &other);

    void ComputeBoundingBox();
    void ComputeNormals(bool, bool, bool);
    int RayIntersect(float (&)[3], float (&)[3], float, float *, bool);
    void ReplaceMaterial(int index, sMaterial *mat);
    unsigned char *CreateStrips();
    void DeleteDrawList();
    void SetDrawListRange(unsigned char, int, int);

    static float fDefMinRenderDim;
    static sGeometry *globallist;
    static bool bVertexWeighting;
};
ENG_ASSERT_SIZE(sGeometry, 0xAC);
ENG_ASSERT_OFFSET(sGeometry, faceFlags, 0x58);
ENG_ASSERT_OFFSET(sGeometry, radius, 0x94);

struct KERNEL_API sPointSpriteGeometry : public sGeometry
{
    float _unk_0xac[4];        // +0xAC
    float minSize;             // +0xBC  1.0
    float sizeScale;           // +0xC0  1.0
    float maxSize;             // +0xC4  64.0

    virtual ~sPointSpriteGeometry();
#ifndef KERNEL_EXPORTS
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone();
#else
    // DLL view: header inlines of the first object (0x10003400-0x1000347f).  IsKindOf tests
    // sRefTarget's IDs directly, skipping sGeometry's 7.
    virtual unsigned int GetClassID() { return 0x1f; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x1f || sRefTarget::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sPointSpriteGeometry(*this); }
#endif
    virtual void CreateDrawList(bool, bool, bool, bool);
    virtual void UpdateDrawList(unsigned int, unsigned int, bool);

    sPointSpriteGeometry(sRuntimeInstance **list = 0);
    sPointSpriteGeometry(sPointSpriteGeometry &other);

    static float fMaxPointSize;
    static bool bVertexSizeAvailable;
};
ENG_ASSERT_SIZE(sPointSpriteGeometry, 0xC8);

// ---------------------------------------------------------------------------
// Textures and materials
// ---------------------------------------------------------------------------
// An sRefTarget: Kernel's ctor (0x10019610, called by sTextureManager::AddTexture with
// malloc(0x54)) runs sRuntimeInstance's ctor, zeroes +0x18..+0x24 (sRefTarget's fields,
// inlined) and stores its own vptr; sh3.exe releases textures through slot 10 DeleteMe
// (Terrain.cpp forest cleanup 0x509040/0x5090d0/0x509770).
// Its vtable/ctor/dtor are not exported (only the members below).
#ifndef KERNEL_EXPORTS
struct KERNEL_API sTexture : public sRefTarget
#else
// DLL view: not a dllexport class.  Only the members below marked KERNEL_API are exported; the
// ctor (0x10019610) and Load (0x10019910) are not, so LTCG gives them register conventions
// (ctor: TexType in eax; Load: this in edi).  Class ID 0x1b (header inlines 0x100194f0/0x10019500,
// emitted in TEXMGR_dx.CPP).
struct sTexture : public sRefTarget
#endif
{
    // refcount +0x18, name +0x1C (texture file name), subObjects +0x20: from sRefTarget
    int   width;               // +0x28
    int   height;              // +0x2C
#ifndef KERNEL_EXPORTS
    char  _pad_0x30[4];
#else
    int   depth;               // +0x30  slices of a volume texture (6: cube faces, 1: plain)
#endif
    unsigned int dataSize;     // +0x34
    int   _unk_0x38;           // +0x38  MatFlag bits (1: alpha, 4: mipmaps, 8: linear filter,
                               //        0x20: clamp, 0x40: colour key, 0x80: anisotropic,
                               //        0x100: auto mipmaps)
    void *pixels;              // +0x3C  pixel buffer (ctor argument 2); sh3.exe's water object
                               //        memsets it (0x4000 bytes) and EngFrees it
#ifndef KERNEL_EXPORTS
    char  _pad_0x40[0x48 - 0x40];
#else
    int   dataFormat;          // +0x40  DataFormat (2: TGA file image, 3: render target, 6: dynamic)
    int   texFormat;           // +0x44  TexFormat (low 6 bits: format index, bit 7: compressed table)
#endif
    int   type;                // +0x48  2: GetPixels reads one face
    void *data;                // +0x4C  device objects (Release releases 3 of them)
    bool  renderTarget;        // +0x50  cleared by Release()
    bool  _unk_0x51;           // +0x51

#if !defined(KERNEL_EXPORTS) && !defined(KERNEL_NO_CLIENT_INLINE_BODIES)
    // never register-cached: movietex.act's Action calls [__imp_?SetData] four times while it
    // caches two binkw32 imports in ebx/edi (codegen-recipes item 1; the body is never emitted)
    __declspec(noinline) void SetData(char *data, DataFormat fmt) { pixels = data; }
    void Release();
    void Update(int, int, int, int, int, int, int, int, int);
    void UpdateMipMap();
    void GetPixels(void *, int, int, PixelFormat *, DataType *);

    static float MaxMaxAnisotropy;
    static float CrtMaxAnisotropy;
    static bool bForcePow2;
    static int maxdimensions;
    static sTexture *globallist;
    static bool bCubeMapAvailable;
    static bool b3DTexAvailable;
    static bool bAutoMipMap;
    static bool bProjectedBumpEnv;
#elif !defined(KERNEL_EXPORTS)
    void SetData(char *data, DataFormat fmt);
    void Release();
    void Update(int, int, int, int, int, int, int, int, int);
    void UpdateMipMap();
    void GetPixels(void *, int, int, PixelFormat *, DataType *);

    static float MaxMaxAnisotropy;
    static float CrtMaxAnisotropy;
    static bool bForcePow2;
    static int maxdimensions;
    static sTexture *globallist;
    static bool bCubeMapAvailable;
    static bool b3DTexAvailable;
    static bool bAutoMipMap;
    static bool bProjectedBumpEnv;
#else
    // DLL view.  SetData (0x10001f50) is a header inline of the first object.
    KERNEL_API void SetData(char *d, DataFormat fmt) { pixels = d; dataFormat = fmt; }
    // ctor 0x10019610 (TEXMGR_dx.CPP; sTextureManager::AddTexture passes its arguments through,
    // with the list inserted before the last one)
    sTexture(char *name, char *data, MatFlag, TexFormat, int w, int h, DataFormat, TexType, int depth,
             sRuntimeInstance **list, bool load);
    // inlined into the ??_E (0x10019770): data read first, EngFree called out of line
    virtual ~sTexture() { void *d = data; Release(); if (d) ::operator delete(d); }
    virtual unsigned int GetClassID() { return 0x1b; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x1b || sRefTarget::IsKindOf(classID); }
    bool Load();               // 0x10019910 (creates the device texture)
    // 0x1001a7c0: a size the device accepts (TEXMGR_dx.CPP; thiscall, so callee-pop like the
    // original's `ret 4`; LTCG passes this in edx)
    int ValidDim(int n);
    KERNEL_API void Release();
    KERNEL_API void Update(int, int, int, int, int, int, int, int, int);
    KERNEL_API void UpdateMipMap();
    KERNEL_API void GetPixels(void *, int, int, PixelFormat *, DataType *);

    KERNEL_API static float MaxMaxAnisotropy;
    KERNEL_API static float CrtMaxAnisotropy;
    KERNEL_API static bool bForcePow2;
    KERNEL_API static int maxdimensions;
    KERNEL_API static sTexture *globallist;
    KERNEL_API static bool bCubeMapAvailable;
    KERNEL_API static bool b3DTexAvailable;
    KERNEL_API static bool bAutoMipMap;
    KERNEL_API static bool bProjectedBumpEnv;
#endif
};
ENG_ASSERT_SIZE(sTexture, 0x54);
ENG_ASSERT_OFFSET(sTexture, pixels, 0x3C);

struct KERNEL_API sTextureManager
{
#ifndef KERNEL_EXPORTS
    char _pad_0x00[0x14];      // size not confirmed
#else
    // DLL view (size 0x18: the implicit operator= copies 6 dwords; ICF folds it with
    // gliGenericImage's, 0x100195e0)
    sTexture *voidTex;         // +0x00  "VoidTexture" (the ctor creates it; ~ and the atexit
                               //        thunk 0x10047ae0 DeleteMe it)
    sTexture *active[4];       // +0x04  texture of each stage
#endif
    void (*restoreCallback)(sTexture *tex, int arg);   // +0x14  device-lost restore (sh3.exe menus)

#ifndef KERNEL_EXPORTS
    sTextureManager();
    ~sTextureManager();
#else
    // DLL view: header inlines of the first object (ctor 0x10001f70 with TEXMGR_dx's sTexture
    // ctor inlined by LTCG, dtor 0x10002030; called by Tex's initializer and atexit thunk)
    sTextureManager()
    {
        voidTex = new(__FILE__, __LINE__) sTexture("VoidTexture", 0, (MatFlag)0, (TexFormat)0, 0, 0,
                                                   (DataFormat)0, (TexType)0, 0, 0, false);
        voidTex->refcount = 1;
        restoreCallback = 0;
    }
    ~sTextureManager() { voidTex->DeleteMe(); }
#endif
    void Init();
#ifdef KERNEL_EXPORTS
    // header inline of the first object (0x10002040); inlined in TEXMGR_dx's Release and Init
    void SetActive(sTexture *t, int stage)
    {
        if (t)
            t->_unk_0x51 = true;
        if (t != active[stage] && t != voidTex)
            MakeActive(t, stage);
    }
#else
    void SetActive(sTexture *, int);
#endif
    void MakeActive(sTexture *, int);
    sTexture *GetTexture(char *name);
    sTexture *AddTexture(char *name, char *path, MatFlag, TexFormat, int, int, DataFormat, TexType, int, bool);
    void InitEval();
    int Eval();

    static int NumTMU;
    static bool bGenericCompression;
    static bool bS3TCCompression;
};
extern KERNEL_API sTextureManager Tex;

struct KERNEL_API sMaterial : public sRefTarget
{
    // ctor (0x1000f1c0): +0x28 = colour argument, +0x2C..+0x34 = ColorToVector(colour),
    // +0x38 = (colour & 0xff) / 255, +0xA4..+0xA7 = bits of the flags argument
    unsigned int color;        // +0x28
#ifndef KERNEL_EXPORTS
    float      colorVec[3];    // +0x2C
    float      alpha;          // +0x38
    char       _pad_0x3c[0x50 - 0x3C];
    sTexture  *textures[4];    // +0x50 (refcounted at +0x18)
    char       _pad_0x60[0xA0 - 0x60];
#else
    // DLL view: one dword per member, as the exported implicit operator= (0x10002130) copies them.
    Quat       colorQ;         // +0x2C  r, g, b, a (the implicit operator= copies it as one Quat)
    int        _unk_0x3c[5];   // +0x3C
    sTexture  *textures[4];    // +0x50 (refcounted at +0x18)
    // +0x60..+0x9F: the ctor fills (0x284c00 / 0x284c01, 0x4c05) per stage, then zeroes two
    // blocks of 4; small arrays, so the implicit operator= copies them dword by dword (an
    // int[16] would be a loop)
    unsigned int _unk_0x60[4][2]; // +0x60  per stage
    int        _unk_0x80[4];   // +0x80
    int        _unk_0x90[4];   // +0x90
#endif
    sRefTarget *_unk_0xa0;     // +0xA0 (refcounted)
    bool       _unk_0xa4;      // +0xA4
    bool       _unk_0xa5;      // +0xA5  flags bit 1
    bool       _unk_0xa6;      // +0xA6  0
    bool       _unk_0xa7;      // +0xA7  flags bit 6

    virtual ~sMaterial();
#ifndef KERNEL_EXPORTS
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone();
#else
    // DLL view: header inlines of the first object (0x10002070-0x1000212f: Clone, GetClassID,
    // IsKindOf, GetColor, SetGlobalPixelShader)
    virtual unsigned int GetClassID() { return 6; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 6 || sRefTarget::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sMaterial(*this); }
#endif

#if !defined(KERNEL_EXPORTS) && !defined(KERNEL_PLAIN_SMATERIAL_CTOR)
    // never register-cached in sh3.exe (scan_impsym.py: 0 cached; called twice without
    // caching in 0x4a8400, 0x4d90f0, 0x5037f0): in-class noinline body (codegen-recipes item 1).
    // KERNEL_PLAIN_SMATERIAL_CTOR (CameraManager.act): a plain declaration; with the inline body
    // the client's local ??_GsMaterial moves to the end phase (docs/cameramanager.md).
    __declspec(noinline) sMaterial(unsigned int c, unsigned int, float, float, float, unsigned int, sTexture *t, sRuntimeInstance **list)
        : sRefTarget(list) { color = c; textures[0] = t; }
#else
    sMaterial(unsigned int, unsigned int, float, float, float, unsigned int, sTexture *, sRuntimeInstance **list);
#endif
    sMaterial(sMaterial &other);

#ifndef KERNEL_EXPORTS
    void GetColor(Quat *);
#else
    void GetColor(Quat *c) { *c = colorQ; }
#endif
    void SetColor(Quat *);
    void Update();
    void SetTexEnvFunction(int, RGBAFunc, RGBASource, RGBASource, RGBASource, RGBAOp, RGBAOp, RGBAOp, RGBAScale,
                           RGBAFunc, RGBASource, RGBASource, RGBASource, RGBAOp, RGBAOp, RGBAScale);
#if !defined(KERNEL_EXPORTS) && !defined(KERNEL_NO_CLIENT_INLINE_BODIES)
    static __declspec(noinline) void __cdecl SetGlobalPixelShader(PixelShaderMode m, sPixelShader *ps)
        { PSMode = m; pGlobalPixelShader = ps; }   // = Kernel 0x10002110; never cached (ENGINE_HEADERS.md)
#elif defined(KERNEL_EXPORTS)
    static void __cdecl SetGlobalPixelShader(PixelShaderMode m, sPixelShader *ps) { PSMode = m; pGlobalPixelShader = ps; }
#else
    static void __cdecl SetGlobalPixelShader(PixelShaderMode, sPixelShader *);
#endif
    static void __cdecl SetBumpEnvParams(int, float, float, float, float, float, float);
    static void __cdecl SetMaxMipMapLevel(int, int);
    static void __cdecl MapTexCoord(int, unsigned int);

    static PixelShaderMode PSMode;
    static sMaterial *globallist;
    static unsigned char TexEnvCaps;
    static sPixelShader *pGlobalPixelShader;
    static float fMaxLODBias;
};
ENG_ASSERT_SIZE(sMaterial, 0xA8);
#ifndef KERNEL_EXPORTS
ENG_ASSERT_OFFSET(sMaterial, alpha, 0x38);
#endif
ENG_ASSERT_OFFSET(sMaterial, _unk_0xa7, 0xA7);

struct KERNEL_API sVertexProgram : public sRefTarget
{
    // ctor (0x1000f590): +0x28 code, +0x2C size, +0x30/+0x34 = 0, +0x38 = 4th argument.
    // Load (0x10016c60) creates the device shader at +0x30 or stores an EngAlloc'd error
    // text at +0x34 and sets +0x39; Unload (0x10016dc0) releases/frees both; Enable
    // (0x10016e70) activates the program only if +0x34 == 0 (sh3.exe Terrain 0x508660 tests it too).
    unsigned char *code;       // +0x28
    unsigned int codeSize;     // +0x2C
    void *shader;              // +0x30  device vertex shader object
    char *errorText;           // +0x34  assembler error text, 0 if loaded fine
    bool _unk_0x38;            // +0x38
    bool loaded;               // +0x39
#ifndef KERNEL_EXPORTS
    char _pad_0x3a[2];

    virtual ~sVertexProgram();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);

    sVertexProgram(char *name, unsigned char *code, unsigned int size, bool);
    sVertexProgram(sVertexProgram &other);
#else
    // DLL view: implicit padding (the implicit copy ctor copies +0x38/+0x39 only) and the
    // first object's header inlines (0x10002930-0x10002abf: GetClassID, IsKindOf, the implicit
    // copy ctor and operator=, ??_E with ~sVertexProgram inlined).
    virtual ~sVertexProgram();
    virtual unsigned int GetClassID() { return 0x1c; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x1c || sRefTarget::IsKindOf(classID); }

    sVertexProgram(char *name, unsigned char *code, unsigned int size, bool);
#endif
private:
    void Load();
public:
    void Unload();
    void Enable();
    static void __cdecl Disable();
    static void __cdecl LoadVParameters(VParamClass, VParamType, int, int, void *);

    static sVertexProgram *VertexProgramsList;
    static bool bAvailable;
    static sVertexProgram *activeprogram;
};
ENG_ASSERT_SIZE(sVertexProgram, 0x3C);
ENG_ASSERT_OFFSET(sVertexProgram, errorText, 0x34);

struct KERNEL_API sPixelShader : public sRefTarget
{
#ifndef KERNEL_EXPORTS
    int  _unk_0x28[4];         // +0x28
#else
    // DLL view: four members (the implicit copy ctor 0x10002b00 copies them one by one), as
    // sVertexProgram.
    unsigned char *code;       // +0x28
    unsigned int codeSize;     // +0x2C
    void *shader;              // +0x30
    char *errorText;           // +0x34
#endif
    bool _unk_0x38;            // +0x38
    bool _unk_0x39;            // +0x39
#ifndef KERNEL_EXPORTS
    char _pad_0x3a[2];

    virtual ~sPixelShader();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);

    sPixelShader(char *name, unsigned char *code, unsigned int size, bool);
    sPixelShader(sPixelShader &other);
#else
    // DLL view: as sVertexProgram (0x10002ac0-0x10002c4f; operator= ICF-folded with
    // sVertexProgram's at 0x10002b40).
    virtual ~sPixelShader();
    virtual unsigned int GetClassID() { return 0x1d; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x1d || sRefTarget::IsKindOf(classID); }

    sPixelShader(char *name, unsigned char *code, unsigned int size, bool);
#endif
    void Load();
    void Unload();
    static void __cdecl LoadVParameters(VParamClass, VParamType, int, int, void *);

    static bool bAvailable;
    static sPixelShader *PixelShadersList;
};
ENG_ASSERT_SIZE(sPixelShader, 0x3C);

#if defined(KERNEL_EXPORTS) && defined(KERNEL_D3D)
extern IDirect3DDevice9 *pD3DDevice;    // 0x100775a4 (OTLENG_dx.CPP)
#endif

struct KERNEL_API sOcclusionQuery : public sRefTarget
{
#if !defined(KERNEL_EXPORTS) || !defined(KERNEL_D3D)
    void        *query;        // +0x28  IDirect3DQuery9*
    unsigned int result;       // +0x2C

    virtual ~sOcclusionQuery();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);

    sOcclusionQuery();
    sOcclusionQuery(sOcclusionQuery &other);
#else
    // DLL view: the first object's header inlines (0x10003220-0x100033bf: ctor, dtor,
    // GetClassID, IsKindOf, the implicit copy ctor and operator=, ??_E).  Without them the
    // relink carves the original's ??_E, whose by-name reference to operator delete[] takes
    // delete[]'s LTCG register convention away (every ??_E then grows by 0x10).
    IDirect3DQuery9 *query;    // +0x28
    unsigned int result;       // +0x2C

    sOcclusionQuery() : sRefTarget((sRuntimeInstance **)&QuerryList)
    {
        query = 0;
        if (pD3DDevice && bAvailable)
            pD3DDevice->CreateQuery(D3DQUERYTYPE_OCCLUSION, &query);
        result = 0;
    }
    virtual ~sOcclusionQuery()
    {
        if (query)
            query->Release();
        query = 0;
    }
    virtual unsigned int GetClassID() { return 0x1e; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x1e || sRefTarget::IsKindOf(classID); }
#endif
    void Create();
    void Delete();
    void StartCounter();
    void StopCounter();
    unsigned int Poll();

    static sOcclusionQuery *QuerryList;
    static bool bAvailable;
};
ENG_ASSERT_SIZE(sOcclusionQuery, 0x30);

// ---------------------------------------------------------------------------
// Camera
// vtable: sObject + [17] SetActive [18] SetWorld [19] ClearViewport [20] Render
// ---------------------------------------------------------------------------
struct KERNEL_API sCamera : public sObject
{
#ifndef KERNEL_EXPORTS
    char _pad_0xb4[0xC4 - 0xB4];    // camera parameters
#else
    // DLL view: one member per dword (the implicit copy ctor 0x10002d70 copies them one by one)
    float _unk_0xb4;                // +0xB4  viewport left/top/right/bottom (screen fractions)
    float _unk_0xb8;
    float _unk_0xbc;
    float _unk_0xc0;
#endif
    // Viewport rectangle in pixels; ProjectToViewport (0x100142f0) scales by
    // (right - left) and (bottom - top).
    int  viewportLeft;              // +0xC4
    int  viewportTop;               // +0xC8
    int  viewportRight;             // +0xCC
    int  viewportBottom;            // +0xD0
    // SetParameters (0x1000f7d0) stores its 5th..10th arguments at +0xD4,+0xE0,+0xE4,+0xEC,
    // +0xD8,+0xDC; SetZRange (0x100141f0) uses +0xD4/+0xE0 as the far/near planes
    // (q = far / (far - near)).
    float zFar;                     // +0xD4
    float _unk_0xd8;                // +0xD8  (SetParameters argument 9)
    float _unk_0xdc;                // +0xDC  (SetParameters argument 10)
    float zNear;                    // +0xE0
    float _unk_0xe4;                // +0xE4  (SetParameters argument 7; 1/x stored at +0xF0)
#ifndef KERNEL_EXPORTS
    char _pad_0xe8[0x108 - 0xE8];
    sObject *worldObject;           // +0x108  SetWorld (0x1000fdd0) stores its argument here
    char _pad_0x10c[0x1DC - 0x10C]; // fog, lights, ...

    virtual ~sCamera();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
#else
    // DLL view: the members as the implicit copy ctor (0x10002d70) and operator= (0x10002f10)
    // copy them, and the first object's header inlines (0x10002cc0-0x1000321f: dtor,
    // GetClassID, IsKindOf, GetColorMask, the implicit copy ctor and operator=, ??_E).
    float _unk_0xe8;                // +0xE8
    float _unk_0xec;
    float _unk_0xf0;
    float _unk_0xf4;
    float _unk_0xf8;
    float _unk_0xfc;
    float _unk_0x100;
    float _unk_0x104;
    sObject *worldObject;           // +0x108  SetWorld (0x1000fdd0) stores its argument here
    sLight *lights[20];             // +0x10C  lights affecting the view
    int nLights;                    // +0x15C
    Quat _unk_0x160;                // +0x160
    Quat planes[6];                 // +0x170  frustum planes (4 sides, near, far)
    sMaterial *_unk_0x1d0;          // +0x1D0
    unsigned int lightState;        // +0x1D4  dLightState when the lights were updated
    float _unk_0x1d8;               // +0x1D8

    virtual ~sCamera()
    {
        SetWorld(0);
        if (activeCamera == this)
            activeCamera = 0;
    }
    virtual unsigned int GetClassID() { return 0xc; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0xc || sObject::IsKindOf(classID); }
#endif
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void ComputeCurrentSector(sObject *world);
    virtual void SetActive();                                        // 17
    virtual void SetWorld(sObject *world);                           // 18
    virtual void ClearViewport(int flags, unsigned int color, unsigned int stencil);   // 19
    virtual void Render();                                           // 20

    sCamera(sObject *parent, sGeometry *geom, float, float, float, float, float, float, float, float);
#ifndef KERNEL_EXPORTS
    sCamera(sCamera &other);
#endif

    void SetParameters(float, float, float, float, float, float, float, float, float, float);
    void SetZRange(float, float);
    void ClearViewport(int flags, unsigned int color, float z, unsigned int stencil);
    void ViewportTo3D(float (&)[3], float (&)[3]);
    bool ProjectToViewport(float *, float (&)[3]);
    void Projection(float *, float *, float &);
    sObject *Pick(int x, int y, int *, float (*)[3], float (*)[3], bool (__cdecl *filter)(sObject *));
    void LowRender(sObject *obj, int);
    void RenderTransparentFaces(float);
    void SetRenderTarget(sTexture *, int, int, float, float, float, float, float);
    void ReleaseRenderTarget();

    void WriteText(int, int, int, char *, unsigned int, int);
    void BeginDrawPrimitive(sMaterial *, int, bool);
    void EndDrawPrimitive();
    void DrawBitmap(float, float, float, float, float, float, float, float, float, float, float, float, float);
    void DrawPrimitive(sPoint **, bool);
    void BeginLines(bool);
    void EndLines();
    void MoveTo2D(float, float, unsigned int);
    void LineTo2D(float, float, unsigned int);
    void MoveTo3D(float (&)[3], unsigned int);
    void LineTo3D(float (&)[3], unsigned int);
    void MoveTo2D(float, float, Quat *);
    void LineTo2D(float, float, Quat *);
    void MoveTo3D(float (&)[3], Quat *);
    void LineTo3D(float (&)[3], Quat *);

#ifndef KERNEL_EXPORTS
    static unsigned char __cdecl GetColorMask();
#else
    static unsigned char __cdecl GetColorMask() { return ColorMask; }
#endif
    static bool __cdecl SetColorMask(unsigned char);
    static bool __cdecl SetClipPlane(double *);
    static void __cdecl EnableDepthWrite(bool);
    static void __cdecl EnableDepthTest(bool);
    static void __cdecl AutoNormalizeNormals(bool);
    static void __cdecl SetGlobalTransparencyFactor(float);
    static bool __cdecl EnableTexGen(unsigned char, unsigned char, unsigned char, TexGenMode, Quat *, Transform3D *, Quat *);
    static bool __cdecl LoadModelViewMatrix(Transform3D *);
    static void __cdecl SetFog(int, unsigned int, float, float, float);
    static void __cdecl EnableRangeFog(bool);
    static void __cdecl EnableSpecular(bool, float);
    static void __cdecl SetDepthBufferFunction(Func);
    static void __cdecl SetBlendFunction(BlendFunc, BlendFunc);
    static void __cdecl SetBlendEquation(BlendEquation);
    static void __cdecl SetBlendConstantColor(Quat &);
    static void __cdecl SetRenderMode(RenderMode);
    static void __cdecl EnableStencil(bool);
    static void __cdecl SetStencilMask(unsigned int);
    static void __cdecl SetStencilFunc(Func, unsigned int, unsigned int);
    static void __cdecl SetStencilOp(StencilOp, StencilOp, StencilOp);
    static void __cdecl SetAlphaFunc(Func, float);
    static void __cdecl SetLineStyle(float, int, bool);
    static void __cdecl SetDepthBufferBias(float, float);

private:
    void UpdateLights();
    void RenderStripList(sObject *, Transform3D &);
    static void __cdecl SortObject(sObject *, float, void *, float, float, float, float, float, float, float, float, float, float, float, float);
    static void __cdecl EnableCulling(bool, bool);
    static void __cdecl BeginDB(sMaterial *);

public:
    static unsigned char ColorBits;
    static unsigned char DepthBits;
    static unsigned char ColorMask;
    static unsigned char AlphaBits;
    static unsigned char StencilBits;
    static float MaxColor;
    static float fGlobalTransparencyFactor;
#ifdef KERNEL_EXPORTS
    // the DLL's view: the sort pool arrays (Object .bss 0x1006c5b8 / 0x100761f8; same
    // decorated names as the client view's pointers)
    static float pool[10000];
    static float *bp[1000];
#else
    static float *pool;
    static float **bp;
#endif
    static int poolpos;
    static int blocks;
    static int left_block;
    static int FrameObjects;
    static int FrameVertices;
    static int FrameFaces;
    static int FrameRenderControllers;
    static float fogDensity;
    static float fogZmax;
    static float fogZmin;
    static int fogcolor;
    static int fogtype;
    static sCamera *camlist;
    static sCamera *activeCamera;
    static bool bReflectionTexGen;
    static unsigned int dwStencilMask;
    static bool bSpecularEnabled;
    static bool sortmode;
    static unsigned int dLightState;
    static sMaterial font;
};
ENG_ASSERT_SIZE(sCamera, 0x1DC);
ENG_ASSERT_OFFSET(sCamera, zNear, 0xE0);
ENG_ASSERT_OFFSET(sCamera, worldObject, 0x108);

// ---------------------------------------------------------------------------
// DLL objects that did not see the lights header (the first object, sInput's): the first object's header inlines contain no light members (kernel.md).
#if !defined(KERNEL_EXPORTS) || !defined(KERNEL_NO_LIGHTS)
// Lights.  vtable: sObject + [17] Affect (pure in sLight)
// ---------------------------------------------------------------------------
#ifndef KERNEL_EXPORTS
struct KERNEL_API sLight : public sObject
{
    float        _unk_0xb4[9];     // +0xB4 colour / attenuation (copied by copy ctor)
    unsigned int _unk_0xd8;        // +0xD8
    int          _unk_0xdc;        // +0xDC  -1
    bool         _unk_0xe0;        // +0xE0
    char         _pad_0xe1[3];

    virtual ~sLight();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual bool Affect(sObject *obj) = 0;                     // 17

    sLight(sObject *parent, sGeometry *geom, unsigned int color, float intensity, sRuntimeInstance **list);
    sLight(sLight &other);
    void UpdateColor();
    static void __cdecl SetLightingParameters(LightParam, LightParam, LightParam, LightParam);

    static LightParam *lParam;
};
ENG_ASSERT_SIZE(sLight, 0xE4);

struct KERNEL_API sAmbientLight : public sLight
{
    virtual ~sAmbientLight();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone();
    virtual bool Affect(sObject *obj);

    sAmbientLight(sObject *parent, sGeometry *geom, unsigned int color, float intensity, sRuntimeInstance **list);
    sAmbientLight(sAmbientLight &other);
};
ENG_ASSERT_SIZE(sAmbientLight, 0xE4);

struct KERNEL_API sParallelLight : public sLight
{
    virtual ~sParallelLight();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone();
    virtual bool Affect(sObject *obj);

    sParallelLight(sObject *parent, sGeometry *geom, unsigned int color, float intensity, sRuntimeInstance **list);
    sParallelLight(sParallelLight &other);
};
ENG_ASSERT_SIZE(sParallelLight, 0xE4);

struct KERNEL_API sSphericalLight : public sLight
{
    float range;               // +0xE4

    virtual ~sSphericalLight();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone();
    virtual bool Affect(sObject *obj);

    sSphericalLight(sObject *parent, sGeometry *geom, unsigned int color, float intensity, float range, sRuntimeInstance **list);
    sSphericalLight(sSphericalLight &other);
};
ENG_ASSERT_SIZE(sSphericalLight, 0xE8);

struct KERNEL_API sConicLight : public sLight
{
    float range;               // +0xE4
    float angle;               // +0xE8

    virtual ~sConicLight();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone();
    virtual bool Affect(sObject *obj);

    sConicLight(sObject *parent, sGeometry *geom, unsigned int color, float intensity, float, float, sRuntimeInstance **list);
    sConicLight(sConicLight &other);
};
ENG_ASSERT_SIZE(sConicLight, 0xEC);
#else
// DLL view of the lights (header inlines of the lights object, 0x10005e40-0x1000658f; class
// IDs: sLight 0xb, ambient 0xd, parallel 0xe, spherical 0xf, conic 0x10).  Same layout as the
// client view.  sConicLight derives from sSphericalLight: its copy constructor and Clone store
// sSphericalLight's vftable first and copy the range through the spherical copy constructor.
struct KERNEL_API sLight : public sObject
{
    float color[3];            // +0xB4  ColorToVector(color)
    float lit[3];              // +0xC0  color * intensity (UpdateColor)
    float diffuse[3];          // +0xCC  color
    float intensity;           // +0xD8
    int   slot;                // +0xDC  index in the device light table, -1
    bool  dirty;               // +0xE0  UpdateColor() pending

    virtual ~sLight() {}
    virtual unsigned int GetClassID() { return 0xb; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0xb || sObject::IsKindOf(classID); }
    virtual bool Affect(sObject *obj) = 0;                     // 17

    sLight(sObject *parent, sGeometry *geom, unsigned int color, float intensity, sRuntimeInstance **list);
    sLight(sLight &other);
    void UpdateColor();
    static void __cdecl SetLightingParameters(LightParam, LightParam, LightParam, LightParam);

    // DLL view: the four current material-source parameters (an array decorates like the
    // client view's pointer, ?lParam@sLight@@2PAW4LightParam@@A; 0x1006ba48)
    static LightParam lParam[4];
};

struct KERNEL_API sAmbientLight : public sLight
{
    sAmbientLight(sObject *parent, sGeometry *geom, unsigned int color, float intensity, sRuntimeInstance **list)
        : sLight(parent, geom, color, intensity, list) {}
    sAmbientLight(sAmbientLight &other) : sLight(other) {}
    virtual unsigned int GetClassID() { return 0xd; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0xd || sLight::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sAmbientLight(*this); }
    virtual ~sAmbientLight() {}
    virtual bool Affect(sObject *obj);
};

struct KERNEL_API sSphericalLight : public sLight
{
    float range;               // +0xE4

    sSphericalLight(sObject *parent, sGeometry *geom, unsigned int color, float intensity, float r, sRuntimeInstance **list)
        : sLight(parent, geom, color, intensity, list) { range = r; }
    sSphericalLight(sSphericalLight &other) : sLight(other) { range = other.range; }
    virtual unsigned int GetClassID() { return 0xf; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0xf || sLight::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sSphericalLight(*this); }
    virtual ~sSphericalLight() {}
    virtual bool Affect(sObject *obj);
};

struct KERNEL_API sParallelLight : public sLight
{
    sParallelLight(sObject *parent, sGeometry *geom, unsigned int color, float intensity, sRuntimeInstance **list)
        : sLight(parent, geom, color, intensity, list) {}
    sParallelLight(sParallelLight &other) : sLight(other) {}
    virtual unsigned int GetClassID() { return 0xe; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0xe || sLight::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sParallelLight(*this); }
    virtual ~sParallelLight() {}
    virtual bool Affect(sObject *obj);
};

struct KERNEL_API sConicLight : public sSphericalLight
{
    float angle;               // +0xE8  half the cone angle (degrees)

    sConicLight(sObject *parent, sGeometry *geom, unsigned int color, float intensity, float r, float a, sRuntimeInstance **list)
        : sSphericalLight(parent, geom, color, intensity, r, list) { angle = (float)fabs(a) * 0.5f; }
    sConicLight(sConicLight &other) : sSphericalLight(other) { angle = other.angle; }
    virtual unsigned int GetClassID() { return 0x10; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x10 || sLight::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sConicLight(*this); }
    virtual ~sConicLight() {}
    virtual bool Affect(sObject *obj);
};
ENG_ASSERT_SIZE(sLight, 0xE4);
ENG_ASSERT_SIZE(sConicLight, 0xEC);
#endif
#endif // KERNEL_NO_LIGHTS

// ---------------------------------------------------------------------------
// Controllers.  vtable: sRefTarget + [11] Reset [12] Stop [13] Assign
// ---------------------------------------------------------------------------
struct KERNEL_API sController : public sRefTarget
{
    sController *self;         // +0x28  points to itself unless shared
    void        *target;       // +0x2C
    float        speed;        // +0x30  1.0
    int          _unk_0x34;    // +0x34
    int          _unk_0x38;    // +0x38
    bool         running;      // +0x3C  Stop() clears it; sRefTarget::Action skips stopped ones
    // (implicit padding to 0x40: the implicit operator= 0x10001b90 copies no bytes after +0x3C)
#ifndef KERNEL_EXPORTS
#ifndef KERNEL_IMPLICIT_SCONTROLLER_DTOR
#ifndef KERNEL_CTL_DTOR_SPEC
    virtual ~sController();
#else   // opt-in (CameraBehavior/build.json KERNEL_CTL_DTOR_SPEC=__declspec(noinline)): in-class client dtor, called
    KERNEL_CTL_DTOR_SPEC virtual ~sController() {}   // through [__imp_] at every site (codegen-recipes item 1)
#endif
#else   // opt-in (SH3Sim/build.json): no user-declared dtor, as in the DLL view; the implicit one is inline, so a direct subclass's
#endif  // ??_G calls [__imp_??1sRefTarget] itself (SH3Sim's CSimImpulse ??_G folds with CSimLink's at 0x10002170).  Vftable unchanged.
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual void Reset();                                    // 11
    virtual void Stop();                                     // 12
    virtual void Assign(void *target, bool *, bool *);      // 13
#else
    // no declared dtor: the exported ??1sController is compiler-generated (a tail jump to
    // ~sRefTarget without restoring the vftable)
    virtual unsigned int GetClassID() { return 0x11; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x11 || sRefTarget::IsKindOf(classID); }
    virtual void Reset() { running = true; }
    virtual void Stop() { running = false; }
    virtual void Assign(void *t, bool *p34, bool *p38) { target = t; _unk_0x34 = (int)p34; _unk_0x38 = (int)p38; }
#endif

    sController(sRuntimeInstance **list);
    sController(sController &other);
#ifndef KERNEL_EXPORTS
    // exported (implicit in Kernel); movietex.act's implicit operator= calls [__imp_??4sController]
    sController &operator=(const sController &other);
#else
    // DLL view (0x10001b90): the derived controllers' implicit operator= call it out of line,
    // which LTCG would otherwise inline: a never-inlined body (the memberwise copy).
    __declspec(noinline) sController &operator=(const sController &o)
    {
        sRefTarget::operator=(o);
        self = o.self;
        target = o.target;
        speed = o.speed;
        _unk_0x34 = o._unk_0x34;
        _unk_0x38 = o._unk_0x38;
        running = o.running;
        return *this;
    }
#endif
};
ENG_ASSERT_SIZE(sController, 0x40);

#ifndef KERNEL_EXPORTS
// Key-framed controller.  vtable: sController + [14] ComputeValue (pure)
struct KERNEL_API sKeyController : public sController
{
    int   _unk_0x40;           // +0x40
    int   _unk_0x44;           // +0x44
    int   _unk_0x48;           // +0x48  -1
    int   keyCount;            // +0x4C
    float *keyTimes;           // +0x50
    float *keyValues;          // +0x54
    unsigned char _unk_0x58;   // +0x58
    unsigned char _unk_0x59;   // +0x59  0xFF
    char  _pad_0x5a[2];

    virtual ~sKeyController();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual void Action(float dt);
    virtual void Reset();
    virtual bool ComputeValue(int key, float t) = 0;          // 14

    sKeyController(sRuntimeInstance **list);
    sKeyController(sKeyController &other);
    void CreateKeys(int count, char *data, int size);
};
ENG_ASSERT_SIZE(sKeyController, 0x5C);

#define KERNEL_KEYCTL_DECL(cls)                                  \
    virtual ~cls();                                              \
    virtual unsigned int GetClassID();                           \
    virtual bool IsKindOf(unsigned int classID);                 \
    virtual sRuntimeInstance *Clone();                           \
    virtual int Load(char *data, int size);                      \
    virtual void Reset();                                        \
    virtual bool ComputeValue(int key, float t);                 \
    cls(sRuntimeInstance **list);                                \
    cls(cls &other);

struct KERNEL_API sByteController : public sKeyController { KERNEL_KEYCTL_DECL(sByteController) };
struct KERNEL_API sFloatController : public sKeyController { KERNEL_KEYCTL_DECL(sFloatController) };
struct KERNEL_API sVectorController : public sKeyController { KERNEL_KEYCTL_DECL(sVectorController) };
struct KERNEL_API sRGBAController : public sKeyController { KERNEL_KEYCTL_DECL(sRGBAController) };
struct KERNEL_API sFloatArrayController : public sKeyController
{
    int _unk_0x5c[4];          // +0x5C
    KERNEL_KEYCTL_DECL(sFloatArrayController)
};
struct KERNEL_API sQuatController : public sKeyController
{
    int _unk_0x5c;             // +0x5C
    KERNEL_KEYCTL_DECL(sQuatController)
    void InitCacheData(int);
};
struct KERNEL_API sTransform3DController : public sKeyController
{
    char _pad_0x5c[0xFC - 0x5C];
    KERNEL_KEYCTL_DECL(sTransform3DController)
    virtual void Action(float dt);
};
#undef KERNEL_KEYCTL_DECL
ENG_ASSERT_SIZE(sByteController, 0x5C);
ENG_ASSERT_SIZE(sFloatController, 0x5C);
ENG_ASSERT_SIZE(sVectorController, 0x5C);
ENG_ASSERT_SIZE(sRGBAController, 0x5C);
ENG_ASSERT_SIZE(sFloatArrayController, 0x6C);
ENG_ASSERT_SIZE(sQuatController, 0x60);
ENG_ASSERT_SIZE(sTransform3DController, 0xFC);
struct KERNEL_API sRenderController : public sController   // Render controller: sController + [14] (pure, name unknown) [15] AfterRender
{
#ifndef KERNEL_CTL_DTOR_SPEC
    virtual ~sRenderController();
#else
    KERNEL_CTL_DTOR_SPEC virtual ~sRenderController() {}   // opt-in, see sController
#endif
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool) = 0;   // slot 14: pure, not exported.  Called before the owner is rendered; name and signature are a reconstruction (same shape as AfterRender).
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool);   // 15

    sRenderController(sRuntimeInstance **list);
    sRenderController(sRenderController &other);
};
ENG_ASSERT_SIZE(sRenderController, 0x40);
#else
// DLL view of the controllers, in the order of Kernel.dll's first object (render controller,
// key controller, float, byte, vector, quat, RGBA, Transform3D, float array: the header
// inlines 0x10003540-0x10004580).  Same layout as the client view above; the members it
// leaves anonymous are named here.  Class IDs: sKeyController 0x12, sRenderController 0x13,
// float 0x14, byte 0x15, quat 0x16, Transform3D 0x17, float array 0x18, vector 0x19, RGBA 0x1a.
struct KERNEL_API sRenderController : public sController
{
    sRenderController(sRuntimeInstance **list) : sController(list) {}
    sRenderController(sRenderController &other) : sController(other) {}
    virtual ~sRenderController() {}
    virtual unsigned int GetClassID() { return 0x13; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x13 || sController::IsKindOf(classID); }
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool) = 0;
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool) {}
};

// Key-framed controller: keyCount keys, times in keyTimes[], values of the subclass type in
// keyValues.  A clone shares the keys of its source (refcounted).
struct KERNEL_API sKeyController : public sController
{
    sKeyController *source;    // +0x40  controller whose keys this one shares (copies), else 0
    float  time;               // +0x44  current time
    int    lastKey;            // +0x48  key of the last ComputeValue, -1
    int    keyCount;           // +0x4C
    float *keyTimes;           // +0x50
    void  *keyValues;          // +0x54
    char   flags;              // +0x58  bits 0-1 interpolation (0 linear, 1 step, 2 Bezier);
                               //        bit 7: Reset() takes key 0 from the target
    char   priority;           // +0x59  -1 (0xFF)

    sKeyController(sRuntimeInstance **list);
    sKeyController(sKeyController &other);
    virtual ~sKeyController()
    {
        if (source)
            source->DeleteMe();
        else {
            EngFree(keyTimes);
            EngFree(keyValues);
        }
    }
    virtual unsigned int GetClassID() { return 0x12; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x12 || sController::IsKindOf(classID); }
    virtual void Action(float dt);
    virtual void Reset();
    virtual bool ComputeValue(int key, float t) = 0;          // 14

    void CreateKeys(int count, char *data, int size);
};

struct KERNEL_API sFloatController : public sKeyController
{
    sFloatController(sRuntimeInstance **list) : sKeyController(list) {}
    sFloatController(sFloatController &other) : sKeyController(other) {}
    virtual ~sFloatController() {}
    virtual unsigned int GetClassID() { return 0x14; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x14 || sKeyController::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sFloatController(*this); }
    virtual int Load(char *data, int size);
    virtual void Reset();
    virtual bool ComputeValue(int key, float t);
};

struct KERNEL_API sByteController : public sKeyController
{
    sByteController(sRuntimeInstance **list) : sKeyController(list) {}
    sByteController(sByteController &other) : sKeyController(other) {}
    virtual ~sByteController() {}
    virtual unsigned int GetClassID() { return 0x15; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x15 || sKeyController::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sByteController(*this); }
    virtual int Load(char *data, int size);
    virtual void Reset();
    virtual bool ComputeValue(int key, float t);
};

struct KERNEL_API sVectorController : public sKeyController
{
    sVectorController(sRuntimeInstance **list) : sKeyController(list) {}
    sVectorController(sVectorController &other) : sKeyController(other) { keyValues = other.keyValues; }
    virtual ~sVectorController() {}
    virtual unsigned int GetClassID() { return 0x19; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x19 || sKeyController::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sVectorController(*this); }
    virtual int Load(char *data, int size);
    virtual void Reset();
    virtual bool ComputeValue(int key, float t);
};

struct KERNEL_API sQuatController : public sKeyController
{
    float *cache;              // +0x5C  4 floats per key interval (InitCacheData)

    sQuatController(sRuntimeInstance **list) : sKeyController(list) { cache = 0; }
    sQuatController(sQuatController &other) : sKeyController(other) { cache = other.cache; }
    virtual ~sQuatController()
    {
        if (!source)
            EngFree(cache);
    }
    virtual unsigned int GetClassID() { return 0x16; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x16 || sKeyController::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sQuatController(*this); }
    virtual int Load(char *data, int size);
    virtual void Reset();
    virtual bool ComputeValue(int key, float t);
    void InitCacheData(int);
};

struct KERNEL_API sRGBAController : public sKeyController
{
    sRGBAController(sRuntimeInstance **list) : sKeyController(list) {}
    sRGBAController(sRGBAController &other) : sKeyController(other) {}
    virtual ~sRGBAController() {}
    virtual unsigned int GetClassID() { return 0x1a; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x1a || sKeyController::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sRGBAController(*this); }
    virtual int Load(char *data, int size);
    virtual void Reset();
    virtual bool ComputeValue(int key, float t);
};

// Combines a rotation (sQuatController) and a translation (sVectorController) sub-controller
// (sRefTarget::controllers) into tr, then applies the two pivot transforms.
struct KERNEL_API sTransform3DController : public sKeyController
{
    Transform3D tr;            // +0x5C  (tr.flag: changed)
    Transform3D pivot;         // +0x90
    Transform3D post;          // +0xC4
    float length;              // +0xF8  -1: take it from the first sub-controller

    sTransform3DController(sRuntimeInstance **list) : sKeyController(list), tr(true), pivot(true), post(true) {}
    sTransform3DController(sTransform3DController &other);
    virtual ~sTransform3DController() {}
    virtual unsigned int GetClassID() { return 0x17; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x17 || sKeyController::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sTransform3DController(*this); }
    virtual int Load(char *data, int size);
    virtual void Action(float dt);
    virtual void Reset();
    virtual bool ComputeValue(int key, float t) { return false; }
};

struct KERNEL_API sFloatArrayController : public sKeyController
{
    int _unk_0x5c[4];          // +0x5C  short *frames, unsigned char *mask, int width, int frameCount

    sFloatArrayController(sRuntimeInstance **list);
    sFloatArrayController(sFloatArrayController &other);
    virtual ~sFloatArrayController();
    virtual unsigned int GetClassID() { return 0x18; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x18 || sKeyController::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) sFloatArrayController(*this); }
    virtual int Load(char *data, int size);
    virtual void Reset();
    virtual bool ComputeValue(int key, float t);
};
ENG_ASSERT_SIZE(sKeyController, 0x5C);
ENG_ASSERT_SIZE(sQuatController, 0x60);
ENG_ASSERT_SIZE(sTransform3DController, 0xFC);
ENG_ASSERT_SIZE(sFloatArrayController, 0x6C);
ENG_ASSERT_OFFSET(sTransform3DController, length, 0xF8);
#endif

// ---------------------------------------------------------------------------
// Utility objects
// ---------------------------------------------------------------------------
struct KERNEL_API sAutoPointer : public sRefTarget
{
    sRefTarget **ref;          // +0x28  where the target pointer lives: the caller's slot given to
                               //        Assign, or by default this->bindings (+0x14)

#ifndef KERNEL_EXPORTS
    // ~sAutoPointer and Get are called through [__imp_] at every site in sh3.exe:
    // never-inlined in-class bodies reproduce that (codegen-recipes.md, item 1).
    // The ctor and Assign stay out-of-line: their IAT slots ARE cached in sh3.exe.
    __declspec(noinline) virtual ~sAutoPointer() {}
#else
    // the target stored in +0x14 must not be deleted by ~sRuntimeInstance
    virtual ~sAutoPointer() { bindings = 0; }
#endif
    virtual void DeleteMe();

    sAutoPointer();
#ifndef KERNEL_EXPORTS
#ifdef KERNEL_INLINE_AUTOPOINTER_COPY
    // inline for CameraManager.act although Kernel exports it: its copy constructor calls
    // [__imp_??0sRefTarget] and stores [__imp_??_7sAutoPointer@@6B@].  Opt-in only: as a
    // default client body it changed SimData.dll's and Utils.dll's relinks (their implicit
    // copies of classes holding an sAutoPointer must call [__imp_??0sAutoPointer]).
    sAutoPointer(sAutoPointer &other) : sRefTarget(other) { ref = other.ref; }
#else
    sAutoPointer(sAutoPointer &other);
#endif
    operator sRefTarget *();
    __declspec(noinline) sRefTarget *Get() { return *ref; }
#else
    sAutoPointer(sAutoPointer &other) : sRefTarget(other) { ref = other.ref; }
    operator sRefTarget *() { return *ref; }
    sRefTarget *Get() { return *ref; }
#endif
    void Assign(sRefTarget *target, void **slot, sVirtual *notify, unsigned int msg);
};
ENG_ASSERT_SIZE(sAutoPointer, 0x2C);

// Finder objects passed to Sweep()/HierarchySweep() (answer in Message()).
struct KERNEL_API sStdNameFinder : public sVirtual
{
    char *name;                // +0x04

#ifndef KERNEL_EXPORTS
    // Called through [__imp_] at both sites of 0x403490 (never register-cached):
    // never-inlined in-class bodies, codegen-recipes.md item 1.
    __declspec(noinline) virtual ~sStdNameFinder() {}
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    __declspec(noinline) sStdNameFinder(char *n) : name(n) {}
#else
    virtual ~sStdNameFinder() {}
    // p1: the sRefTarget being swept; answers it when its name equals ours
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    {
        if (((sRefTarget *)p1)->name && !strcmp(((sRefTarget *)p1)->name, name))
            return (int)p1;
        return 0;
    }
    sStdNameFinder(char *n) : name(n) {}
#endif
};
ENG_ASSERT_SIZE(sStdNameFinder, 0x8);

struct KERNEL_API sStdIDFinder : public sVirtual
{
    unsigned int  id0;         // +0x04
    unsigned int  id1;         // +0x08
    unsigned char mode;        // +0x0C  bit 1: id1 is a class ID (IsKindOf), bit 0: recurse
                               // (implicit padding: an explicit char array would make the
                               //  local finders of FindByID & co. /GS buffers)

#ifndef KERNEL_EXPORTS
    virtual ~sStdIDFinder();
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    sStdIDFinder(unsigned int id0, unsigned int id1, unsigned char mode);
#else
    virtual ~sStdIDFinder() {}
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    sStdIDFinder(unsigned int i0, unsigned int i1, unsigned char m) { id0 = i0; id1 = i1; mode = m; }
#endif
};
ENG_ASSERT_SIZE(sStdIDFinder, 0x10);

struct KERNEL_API sHashTable
{
    int   bits;                // +0x04  log2 of the bucket count
    int   _unk_0x08;           // +0x08  key mode 0..3 (see sHashTable::Add)
    void *table;               // +0x0C  sRuntimeInstance *[1 << bits] bucket chains

#ifndef KERNEL_EXPORTS
    virtual ~sHashTable();
    virtual int HashFunc(unsigned int key);
#else
    virtual ~sHashTable() { Clean(); EngFree(table); table = 0; }
    virtual int HashFunc(unsigned int key) { return (key >> 2) & ((1 << bits) - 1); }
#endif

    sHashTable(int bits, int);
    void Clean();
    void Add(unsigned int *id, sRuntimeInstance *inst);
    sRuntimeInstance *Find(unsigned int *id);
};
ENG_ASSERT_SIZE(sHashTable, 0x10);

struct KERNEL_API sAssocTable : public sVirtual
{
#ifndef KERNEL_EXPORTS
    char _pad_0x04[0xC08 - 0x04];

    virtual ~sAssocTable();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);

    sAssocTable();
    unsigned char Hash(unsigned int);
    sVirtual *GetPtr(unsigned int);
#else
    // 256 buckets of {key, value} pairs sorted by key; a negative key marks an owned sVirtual
    struct Entry { unsigned int key; unsigned int value; };
    struct Bucket { unsigned int count; unsigned int capacity; Entry *data; };
    Bucket bucket[256];        // +0x004
    unsigned int pos;          // +0xC04  insertion point left by the last Get()

    virtual ~sAssocTable();
    virtual unsigned int GetClassID() { return 0x20; }
    virtual bool IsKindOf(unsigned int classID) { return classID == 0x20 || sVirtual::IsKindOf(classID); }

    sAssocTable() { memset(bucket, 0, sizeof(bucket)); }
    unsigned char Hash(unsigned int k) { return (unsigned char)((((k >> 8 ^ k) >> 8 ^ k) >> 8) ^ k); }
    sVirtual *GetPtr(unsigned int k) { unsigned int *v = Get(k); if (v) return (sVirtual *)*v; return 0; }
#endif
    unsigned int *Get(unsigned int);
    void Set(unsigned int key, unsigned int value);
    void Remove(unsigned int);
    void DeleteVirtual(unsigned int *);

    static sAssocTable GlobalRepository;
};

#if !defined(KERNEL_EXPORTS) || !defined(KERNEL_NO_INPUT)   // not seen by the first object
// Keyboard/mouse state.  sh3.exe derives its own input class from it and
// stores it in sInput::Input.  vtable: [0] EnableMouse [1] IsMouseEnabled
// [2] SetMouseSenzitivity (no virtual destructor).
// Both state arrays are float and indexed by VK_ code; sh3.exe copies keys[] into
// prevKeys[] every frame (memcpy) and compares them with fcomp.  sh3.exe's derived
// class never calls an sInput constructor (none is imported), so the exported
// ??0sInput@@QAE@XZ is deliberately not declared: the implicit inline one is used
// and its vptr store is dead.
struct KERNEL_API sInput
{ ENG_NO_IMPLICIT_MOVE(sInput)
    float prevKeys[256];       // +0x004  previous frame
    float keys[256];           // +0x404  current frame; [0xb0]/[0xb1] carry mouse deltas
    int   mouseX;              // +0x804  client coordinates (y from the bottom)
    int   mouseY;              // +0x808

    virtual bool EnableMouse(bool enable);
    virtual bool IsMouseEnabled();
    virtual void SetMouseSenzitivity(float x, float y);

    void Init();

    static sInput *Input;
};
ENG_ASSERT_SIZE(sInput, 0x80C);
#endif // KERNEL_NO_INPUT

struct KERNEL_API sBiCubicEvaluator
{ ENG_NO_IMPLICIT_MOVE(sBiCubicEvaluator)
#ifdef KERNEL_EXPORTS
    // DLL view: the patch coefficients (Math.cpp's sBiCubicData); the exported implicit
    // operator= (0x10001250, 15-dword copy) is emitted by the first object.
    float c[9];                // +0x00
    float t[3];                // +0x24
    float s[3];                // +0x30

#endif
    void SetTriangle(float (&)[3], float (&)[3], float (&)[3], float (&)[3], float (&)[3], float (&)[3]);
    void EvalY(float, float, float *, float (*)[3]);
    static void __cdecl ComputeMeshNormals(float (*)[3], float (*)[3], unsigned short (*)[3], int, float);
};

#ifndef KERNEL_EXPORTS
struct KERNEL_API gliGenericImage
{
    ~gliGenericImage();
};
#elif defined(KERNEL_GLI_IMAGE)
// DLL view: defined only for TEXMGR_dx.CPP and tga.cpp (KERNEL_GLI_IMAGE).  The other objects
// never saw it: its implicit operator= (exported, 0x100195e0) is emitted in TEXMGR_dx's object.
// Size 0x18 (M. Kilgard's gli image, without cmapFormat).
struct KERNEL_API gliGenericImage
{
    int width;                 // +0x00
    int height;                // +0x04
    int format;                // +0x08  0: 32-bit BGRA (16-bit 1555 expanded), 1: luminance,
                               //        2: 24-bit BGR, 3: colour indexed
    int cmapEntries;           // +0x0C
    unsigned char *cmap;       // +0x10  RGB triples
    unsigned char *pixels;     // +0x14

    ~gliGenericImage();
};
#endif

#if !defined(KERNEL_EXPORTS) || !defined(KERNEL_NO_ANSWER)  // seen first by Load.cpp
// ---------------------------------------------------------------------------
// Network "answer" server used by the editor connection.
// vtable: [0] ~cAnswer [1] Answer (pure) [2] CheckVersion [3] AcceptConnexion
// ---------------------------------------------------------------------------
class KERNEL_API cAnswer
{
public:
    int  sock;                 // +0x0004  listening socket, then the accepted one (-1: none)
    int  port;                 // +0x0008  param + 5001
    char buffer[0x2010 - 0x0C]; // +0x000C request: 3 ints + data; reply: length + data
#ifdef KERNEL_EXPORTS
    char *data;                // +0x2010  current chunk (EngAlloc'd; Answer may replace it)
    int   dataSize;            // +0x2014
#else
    int  _unk_0x2010;          // +0x2010
    int  _unk_0x2014;          // +0x2014
#endif
    bool connected;            // +0x2018  a client was accepted
#ifndef KERNEL_EXPORTS
    char _pad_0x2019[3];
#endif                         // (DLL: implicit padding; cAnswer's implicit copy/operator= stop at +0x2018)

    virtual ~cAnswer();
    virtual int Answer(int, int, int) = 0;
#ifndef KERNEL_EXPORTS
    virtual bool CheckVersion(_iobuf *f);
    virtual bool AcceptConnexion();
#else
    // DLL view: header inlines (LTCG COMDATs folded by ICF into 0x10007090 and 0x10012300)
    virtual bool CheckVersion(_iobuf *f) { return true; }
    virtual bool AcceptConnexion() { return true; }
#endif

    cAnswer(int port);
    bool Poll();
    bool Load(char *file);
};
ENG_ASSERT_SIZE(cAnswer, 0x201C);

class KERNEL_API cEngAnswer : public cAnswer
{
public: ENG_NO_IMPLICIT_MOVE(cEngAnswer)
#ifdef KERNEL_EXPORTS
    // DLL view (Load.cpp).  A clone request (chunk 11), resolved by CreateClones once the
    // source object exists.  Not exported (nested class): its ctor (0x100071c0, emitted before
    // cEngAnswer's own inlines) got an LTCG convention (list in eax, this in esi); its ??_E is
    // sBind's (0x10007440, ICF).  Size 0x44.
    struct sCloneRequest : public sRuntimeInstance
    {
        struct Data                  // +0x18, copied as a whole from the chunk
        {
            unsigned int parent[2];  // +0x18
            unsigned int source[2];  // +0x20
            float        pos[3];     // +0x28
            float        rot[3];     // +0x34
        } d;
        int flags;                   // +0x40  1: clone the sub-hierarchy too

        sCloneRequest(sRuntimeInstance **list, int f) : sRuntimeInstance(list) { flags = f; }
    };

    sRuntimeInstance *clones;  // +0x201C  sCloneRequest chain
    char  path[0x200];         // +0x2020  "tex/<name>"
    unsigned int tex[4];       // +0x2220  texture of the last material / texture-layer chunk:
                               //          [0] file time (rounded up to even, FAT), [1] format
                               //          (low byte MatFlag, then TexFormat), [2..3] its ID
                               //          (an array: the implicit operator= copies it element
                               //          by element, the copy ctor as a block)
    sTexture **pendingTex;     // +0x2230  slot waiting for the texture data (chunk 3)
    bool  fromFile;            // +0x2234  set by CheckVersion: the data comes from a file
    int   merging;             // +0x2238  Merge(): keep the current world
    sObject *world;            // +0x223C
    sSector *root;             // +0x2240
#else
    char _pad_0x201c[0x2230 - 0x201C];
    int  _unk_0x2230;
    bool _unk_0x2234;
    char _pad_0x2235[3];
    int  _unk_0x2238;
    int  _unk_0x223c;
    int  _unk_0x2240;
#endif
    sObject   **objectList;    // +0x2244  &sObject::globallist
    sMaterial **materialList;  // +0x2248  &sMaterial::globallist
    sGeometry **geometryList;  // +0x224C  &sGeometry::globallist

    // No declared dtor in either view: Kernel.dll's ??1cEngAnswer (0x100071e0) is the
    // compiler-generated tail jump to ~cAnswer.
    // Client view: no declared dtor.  sh3.exe imports no ??1cEngAnswer, and the scene
    // loader's ??_G (0x4d7760) calls [__imp_??1cAnswer] directly with no cEngAnswer vptr
    // store in between, which is what cl's implicit (compiler-generated) dtor produces;
    // an inline empty user dtor would restore the imported vftable first.
    virtual int Answer(int, int, int);
    virtual bool CheckVersion(_iobuf *f);

    cEngAnswer(int port);
    void SetWorld(sObject *world);
    void Merge(char *);
    sTexture *CreateTexture(char *, unsigned int, unsigned int);
    void CreateClones(sObject *);

    static sMaterial stdmat;
};
ENG_ASSERT_SIZE(cEngAnswer, 0x2250);

class KERNEL_API cServer
{
public:
#ifdef KERNEL_EXPORTS
    // DLL view: the members (size 0x2094: the implicit operator=, 0x10007070, copies 0x825
    // dwords) and the header-inline AccesResponseData (0x10007060, emitted in Load.cpp).
    // The code is cServer/cServer.cpp, a non-/GL library object.
    int   sock;                // +0x0000  -1: none
    int   port;                // +0x0004  param + 5001
    char  buffer[0x2004];      // +0x0008  request: 3 ints + data; reply: size + first data
    char  host[0x80];          // +0x200C
    char *response;            // +0x208C  EngAlloc'd reply (GetResponseData hands it over)
    bool  connected;           // +0x2090
#endif
    cServer(char *host, int port);
    ~cServer();
    int Request(int, int, char *, int);
    char *GetResponseData();
#ifdef KERNEL_EXPORTS
    char *AccesResponseData() { return response; }
#else
    char *AccesResponseData();
#endif
private:
    bool Connect();
};

#endif // KERNEL_NO_ANSWER

#endif // KERNEL_KERNEL_H
