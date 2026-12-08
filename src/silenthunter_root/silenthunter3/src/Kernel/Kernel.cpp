// Kernel.cpp - stands for Kernel.dll's FIRST LTCG object (real name unknown; chosen name).
//
// That object starts at 0x10001000 with operator delete (= EngFree, ICF) and operator delete[] (LTCG gave
// it a custom convention: pointer in esi), then emits every header-inline member of the engine
// classes (0x100010b0-0x10004580, see Kernel.h's KERNEL_EXPORTS view), then its own code: the
// key-framed controllers (0x10004590-0x10005cc0).  The other TUs need its IL so that LTCG
// inlines EngFree as the original did.
#include <stdlib.h>
#include <malloc.h>
// The allocator comes first in the object (0x10001000, before the header inlines at
// 0x100010b0), so it is defined before the class header is included.
__declspec(dllexport) void EngFree(void *p);
extern __declspec(dllexport) int allocsize;
extern __declspec(dllexport) void (__cdecl *WriteMessage)(char *);

// EngFree itself is defined in Math.cpp (end of file): its "Memory OK" literal sits in the
// .rdata block of the object that defines it, and the original has it at 0x10056190, between
// Load's and Object's blocks, i.e. in Math's (Math has no other .rdata).  Its out-of-line copy
// is byte-identical to the scalar operator delete (Kernel.h, EngFree inlined), which this
// object emits first, so ICF folds the two at 0x10001000.
// The engine in one paragraph: everything is a runtime instance (sRuntimeInstance, Runtime.cpp)
// created by name through its runtime class; a scene is a tree of sObjects (Object.cpp) with a
// local and a world Transform3D, a geometry (mesh + materials, OTLENG_dx/TEXMGR_dx.CPP) and two
// lists of controllers: action controllers (Action(dt) every tick) and render controllers
// (BeforeRender/AfterRender around drawing).  Load.cpp reads the chunked object/geometry data.
// The controllers of this file play key-framed animation tracks (float, byte, vector, quaternion,
// colour, transform, float array) on their target.

// The scalar delete's out-of-line copy (EngFree inlined) is byte-identical to EngFree and ICF
// folds it there: d3dx9.lib's own `delete` calls land on 0x10001000.  Its only external caller
// is d3dx9.lib, so the matcher's D3DX-less link needs the reference spelled out, or LTCG gives
// the copy a register convention.
// FITTED: link directive only (no code or data); stands in for d3dx9.lib's reference.
#pragma comment(linker, "/include:??3@YAXPAX@Z")

// FUNCTION: KERNEL 0x10001060
void operator delete[](void *p)
{
    EngFree(p);
}

// The first object did not see the lights, sInput and cAnswer classes: its header inlines
// (0x100010b0-0x10004580) contain none of their members.
#define KERNEL_NO_LIGHTS
#define KERNEL_NO_INPUT
#define KERNEL_NO_ANSWER
#include <string.h>
#include <math.h>
#include "KernelImpl.h"          // VectorCopy, ComposeTransform, RelativeTransform (header inlines)
STAB_SWITCH(FixKernelControllers, 1)    // K-Controllers (1): step-interpolated float/vector tracks
// K-Controllers (2), a category A part (StabOn): sFloatArrayController::Reset's 1 / scale for a flat frame
// (scale 0, or a denormal one: inv +inf) gave (v - mid) * inf = NaN, converted to short by _ftol2 (0x10047844): 0.
// The decoded value is mid + short * scale = mid either way, so inv 0 (all shorts 0) changes nothing visible.
static inline float FaInvScale(float scale)
{
    if (!StabOn())
        return 1.0f / scale;            // the original (+inf for a flat frame)
    if (!(scale > 0.0f))
        return 0.0f;
    float inv = 1.0f / scale;
    return inv < 3.0e38f ? inv : 0.0f;
}

// FUNCTION: KERNEL 0x10001120
// out = tr applied to the point v; an ordinary function of the first object.  LTCG gives it
// eax = tr, ecx = v, edx = out, and keeps LowRender's cross-module call out of line.
// FITTED: noinline keeps LowRender's call out of line, as in the original (our LTCG would inline it)
__declspec(noinline) void TransformPoint(Transform3D &tr, float (&v)[3], float (&out)[3])
{
    float x = tr.m[0][2] * v[2] + tr.m[0][1] * v[1] + tr.m[0][0] * v[0] + tr.t[0];
    float y = tr.m[1][2] * v[2] + tr.m[1][0] * v[0] + tr.m[1][1] * v[1] + tr.t[1];
    out[2] = tr.m[2][2] * v[2] + tr.m[2][0] * v[0] + tr.m[2][1] * v[1] + tr.t[2];
    out[0] = x;
    out[1] = y;
}

// ---------------------------------------------------------------------------
// Header-inline members of the runtime classes (Kernel.h, KERNEL_EXPORTS view).  The original
// first object emits them at the class definitions; list this TU first in an ltcgmatch run so
// that its object emits them here as well.
// FUNCTION: KERNEL 0x10001270 sVirtual::GetClassID
// FUNCTION: KERNEL 0x10001280 sVirtual::IsKindOf
// FUNCTION: KERNEL 0x10001290 sVirtual::Message (= sRuntimeClass::Load, GetData by ICF)
// FUNCTION: KERNEL 0x100012a0 sVirtual::sVirtual()
// FUNCTION: KERNEL 0x100012b0 sVirtual::sVirtual(const sVirtual &)
// FUNCTION: KERNEL 0x100012c0 sVirtual::operator=
// FUNCTION: KERNEL 0x100012d0 sVirtual::`vector deleting destructor'
// FUNCTION: KERNEL 0x10001370 sAutoList::GetClassID
// FUNCTION: KERNEL 0x10001380 sAutoList::IsKindOf
// FUNCTION: KERNEL 0x100013a0 sAutoList::SweepSubObjects
// FUNCTION: KERNEL 0x100013b0 sAutoList::sAutoList(const sAutoList &)
// FUNCTION: KERNEL 0x100013d0 sAutoList::operator=
// FUNCTION: KERNEL 0x100013f0 sAutoList::`vector deleting destructor'
// FUNCTION: KERNEL 0x100014a0 sRuntimeClass::GetClassID
// FUNCTION: KERNEL 0x100014b0 sRuntimeClass::IsKindOf
// FUNCTION: KERNEL 0x100014d0 sRuntimeInstance::Clone (= GetRuntimeClass, sRuntimeClass::GetInfo by ICF)
// FUNCTION: KERNEL 0x100014e0 sAutoList::~sAutoList (= ~sRuntimeClass by ICF)
// FUNCTION: KERNEL 0x10001510 sRuntimeClass::sRuntimeClass(const sRuntimeClass &)
// FUNCTION: KERNEL 0x10001550 sRuntimeClass::operator=
// FUNCTION: KERNEL 0x10001580 sRuntimeClass::`vector deleting destructor'
// FUNCTION: KERNEL 0x10001630 sStdIDFinder::sStdIDFinder(id0, id1, mode)
// FUNCTION: KERNEL 0x10001650 sStdIDFinder::sStdIDFinder(const sStdIDFinder &)
// FUNCTION: KERNEL 0x10001680 sStdIDFinder::operator=
// FUNCTION: KERNEL 0x100016a0 sStdIDFinder::`vector deleting destructor'
// FUNCTION: KERNEL 0x10001700 sRuntimeInstance::GetClassID
// FUNCTION: KERNEL 0x10001710 sRuntimeInstance::IsKindOf
// FUNCTION: KERNEL 0x10001730 sRuntimeInstance::Load
// FUNCTION: KERNEL 0x10001760 sRuntimeInstance::GetData
// FUNCTION: KERNEL 0x10001790 sRuntimeInstance::FindBypID
// FUNCTION: KERNEL 0x100017b0 sRuntimeInstance::operator=
// FUNCTION: KERNEL 0x100017e0 sRefTarget::GetClassID
// FUNCTION: KERNEL 0x100017f0 sRefTarget::IsKindOf
// FUNCTION: KERNEL 0x10001820 sRefTarget::DeleteMe
// FUNCTION: KERNEL 0x10001840 sRefTarget::operator=
// FUNCTION: KERNEL 0x10001880 sRefTarget::`default constructor closure'
// FUNCTION: KERNEL 0x100018b0 sStdNameFinder::sStdNameFinder(char *)
// FUNCTION: KERNEL 0x100018d0 sStdNameFinder::Message
// FUNCTION: KERNEL 0x10001930 sVirtual::~sVirtual (= ~sStdIDFinder, ~sStdNameFinder by ICF)
// FUNCTION: KERNEL 0x10001940 sStdNameFinder::sStdNameFinder(const sStdNameFinder &)
// FUNCTION: KERNEL 0x10001960 sStdNameFinder::operator=
// FUNCTION: KERNEL 0x10001970 sStdNameFinder::`vector deleting destructor'
// FUNCTION: KERNEL 0x100019d0 sAutoPointer::~sAutoPointer
// FUNCTION: KERNEL 0x100019f0 sAutoPointer::Get (= operator sRefTarget * by ICF)
// FUNCTION: KERNEL 0x10001a00 sAutoPointer::sAutoPointer(sAutoPointer &)
// FUNCTION: KERNEL 0x10001a30 sAutoPointer::operator=
// FUNCTION: KERNEL 0x10001a80 sAutoPointer::`vector deleting destructor'
// FUNCTION: KERNEL 0x10001b00 sController::GetClassID
// FUNCTION: KERNEL 0x10001b10 sController::IsKindOf
// FUNCTION: KERNEL 0x10001b40 sController::Reset
// FUNCTION: KERNEL 0x10001b50 sController::Stop
// FUNCTION: KERNEL 0x10001b60 sController::Assign
// FUNCTION: KERNEL 0x10001b80 sController::~sController
// FUNCTION: KERNEL 0x10001b90 sController::operator=
// FUNCTION: KERNEL 0x10001c00 sHashTable::~sHashTable
// FUNCTION: KERNEL 0x10001c70 sHashTable::HashFunc
// FUNCTION: KERNEL 0x10001c90 sHashTable::sHashTable(const sHashTable &)
// FUNCTION: KERNEL 0x10001cc0 sHashTable::operator=
// FUNCTION: KERNEL 0x10001ce0 sHashTable::`vector deleting destructor'
// FUNCTION: KERNEL 0x10001dd0 sAssocTable::sAssocTable()
// FUNCTION: KERNEL 0x10001df0 sAssocTable::GetClassID
// FUNCTION: KERNEL 0x10001e00 sAssocTable::IsKindOf
// FUNCTION: KERNEL 0x10001e20 sAssocTable::Hash
// FUNCTION: KERNEL 0x10001e40 sAssocTable::GetPtr
// FUNCTION: KERNEL 0x10001e60 sAssocTable::sAssocTable(const sAssocTable &)
// FUNCTION: KERNEL 0x10001e90 sAssocTable::operator=
// FUNCTION: KERNEL 0x10001ee0 sAssocTable::`vector deleting destructor'

// ---------------------------------------------------------------------------
// Header-inline members of the scene-graph classes (Kernel.h, KERNEL_EXPORTS view; only
// those written so far).
// FUNCTION: KERNEL 0x100024e0 sObject::GetClassID
// FUNCTION: KERNEL 0x100024f0 sObject::IsKindOf
// FUNCTION: KERNEL 0x10002130 sMaterial::operator=
// FUNCTION: KERNEL 0x10002320 sGeometry::operator=
// FUNCTION: KERNEL 0x10002520 sObject::operator=
// FUNCTION: KERNEL 0x10002600 sVisSector::sVisSector
// FUNCTION: KERNEL 0x10002620 sVisSector::operator=
// FUNCTION: KERNEL 0x10002640 sSector::sSector(sObject *, sGeometry *, sRuntimeInstance **)
// FUNCTION: KERNEL 0x10002670 sSector::GetClassID
// FUNCTION: KERNEL 0x10002680 sSector::IsKindOf
// FUNCTION: KERNEL 0x100026b0 sSector::InSector (= sInput::EnableMouse by ICF)
// FUNCTION: KERNEL 0x100026c0 sSector::sSector(sSector &)
// FUNCTION: KERNEL 0x100026f0 sSector::operator=
// FUNCTION: KERNEL 0x10002720 sSector::`vector deleting destructor'
// FUNCTION: KERNEL 0x10002790 sSectorAlignedBox::GetClassID
// FUNCTION: KERNEL 0x100027a0 sSectorAlignedBox::IsKindOf
// FUNCTION: KERNEL 0x100027e0 sSectorAlignedBox::~sSectorAlignedBox
// FUNCTION: KERNEL 0x100027f0 sSectorAlignedBox::sSectorAlignedBox(sSectorAlignedBox &)
// FUNCTION: KERNEL 0x10002850 sSectorAlignedBox::operator=
// FUNCTION: KERNEL 0x100028c0 sSectorAlignedBox::`vector deleting destructor'
// FUNCTION: KERNEL 0x10002930 sVertexProgram::GetClassID
// FUNCTION: KERNEL 0x10002940 sVertexProgram::IsKindOf
// FUNCTION: KERNEL 0x10002970 sVertexProgram::sVertexProgram(sVertexProgram &)
// FUNCTION: KERNEL 0x100029b0 sVertexProgram::`vector deleting destructor'
// FUNCTION: KERNEL 0x10002ac0 sPixelShader::GetClassID
// FUNCTION: KERNEL 0x10002ad0 sPixelShader::IsKindOf
// FUNCTION: KERNEL 0x10002b00 sPixelShader::sPixelShader(sPixelShader &)
// FUNCTION: KERNEL 0x10002b40 sPixelShader::operator= (= sVertexProgram::operator= by ICF)
// FUNCTION: KERNEL 0x10002bb0 sPixelShader::`vector deleting destructor'
// FUNCTION: KERNEL 0x10002cc0 sCamera::~sCamera
// FUNCTION: KERNEL 0x10002d20 sCamera::GetClassID
// FUNCTION: KERNEL 0x10002d30 sCamera::IsKindOf
// FUNCTION: KERNEL 0x10002d60 sCamera::GetColorMask
// FUNCTION: KERNEL 0x10002d70 sCamera::sCamera(sCamera &)
// FUNCTION: KERNEL 0x10002f10 sCamera::operator=
// FUNCTION: KERNEL 0x10003170 sCamera::`vector deleting destructor'
// FUNCTION: KERNEL 0x10003220 sOcclusionQuery::sOcclusionQuery()
// FUNCTION: KERNEL 0x10003270 sOcclusionQuery::~sOcclusionQuery
// FUNCTION: KERNEL 0x100032a0 sOcclusionQuery::GetClassID
// FUNCTION: KERNEL 0x100032b0 sOcclusionQuery::IsKindOf
// FUNCTION: KERNEL 0x100032e0 sOcclusionQuery::sOcclusionQuery(sOcclusionQuery &)
// FUNCTION: KERNEL 0x10003310 sOcclusionQuery::operator=
// FUNCTION: KERNEL 0x10003360 sOcclusionQuery::`vector deleting destructor'

// ---------------------------------------------------------------------------
// Header-inline members of Transform3D and the controllers (Kernel.h, KERNEL_EXPORTS view).
// FUNCTION: KERNEL 0x100010b0 Transform3D::Transform3D
// FUNCTION: KERNEL 0x100010d0 Transform3D::GetColumn
// FUNCTION: KERNEL 0x100010f0 Transform3D::operator=
// FUNCTION: KERNEL 0x10001110 Transform3D::`default constructor closure'
// FUNCTION: KERNEL 0x10003540 sRenderController::sRenderController(sRuntimeInstance **)
// FUNCTION: KERNEL 0x10003580 sRenderController::sRenderController(sRenderController &)
// FUNCTION: KERNEL 0x100035d0 sRenderController::~sRenderController
// FUNCTION: KERNEL 0x100035e0 sRenderController::GetClassID
// FUNCTION: KERNEL 0x100035f0 sRenderController::IsKindOf
// FUNCTION: KERNEL 0x10003620 sRenderController::AfterRender
// FUNCTION: KERNEL 0x10003630 sRenderController::operator=
// FUNCTION: KERNEL 0x10003650 sRenderController::`vector deleting destructor'
// FUNCTION: KERNEL 0x100036c0 sKeyController::GetClassID
// FUNCTION: KERNEL 0x100036d0 sKeyController::IsKindOf
// FUNCTION: KERNEL 0x10003700 sKeyController::operator= (= byte/float/RGBA/vector by ICF)
// FUNCTION: KERNEL 0x10003750 sFloatController::sFloatController(sRuntimeInstance **)
// FUNCTION: KERNEL 0x100037b0 sFloatController::sFloatController(sFloatController &)
// FUNCTION: KERNEL 0x100037d0 sFloatController::GetClassID
// FUNCTION: KERNEL 0x100037e0 sFloatController::IsKindOf
// FUNCTION: KERNEL 0x10003820 sFloatController::Clone
// FUNCTION: KERNEL 0x10003870 sByteController::sByteController(sRuntimeInstance **)
// FUNCTION: KERNEL 0x100038d0 sByteController::sByteController(sByteController &)
// FUNCTION: KERNEL 0x100038f0 sByteController::GetClassID
// FUNCTION: KERNEL 0x10003900 sByteController::IsKindOf
// FUNCTION: KERNEL 0x10003940 sByteController::Clone
// FUNCTION: KERNEL 0x10003990 sKeyController::`vector deleting destructor' (= byte/float/vector/RGBA)
// FUNCTION: KERNEL 0x10003af0 sVectorController::sVectorController(sRuntimeInstance **)
// FUNCTION: KERNEL 0x10003b50 sVectorController::sVectorController(sVectorController &)
// FUNCTION: KERNEL 0x10003b80 sVectorController::GetClassID
// FUNCTION: KERNEL 0x10003b90 sVectorController::IsKindOf
// FUNCTION: KERNEL 0x10003bd0 sVectorController::Clone
// FUNCTION: KERNEL 0x10003c20 sQuatController::sQuatController(sRuntimeInstance **)
// FUNCTION: KERNEL 0x10003c80 sQuatController::sQuatController(sQuatController &)
// FUNCTION: KERNEL 0x10003cb0 sQuatController::~sQuatController
// FUNCTION: KERNEL 0x10003d10 sQuatController::GetClassID
// FUNCTION: KERNEL 0x10003d20 sQuatController::IsKindOf
// FUNCTION: KERNEL 0x10003d60 sQuatController::Clone
// FUNCTION: KERNEL 0x10003db0 sQuatController::operator=
// FUNCTION: KERNEL 0x10003e00 sQuatController::`vector deleting destructor'
// FUNCTION: KERNEL 0x10003f90 sRGBAController::sRGBAController(sRuntimeInstance **)
// FUNCTION: KERNEL 0x10003ff0 sRGBAController::sRGBAController(sRGBAController &)
// FUNCTION: KERNEL 0x10004010 sRGBAController::GetClassID
// FUNCTION: KERNEL 0x10004020 sRGBAController::IsKindOf
// FUNCTION: KERNEL 0x10004060 sRGBAController::Clone
// FUNCTION: KERNEL 0x100040b0 sTransform3DController::sTransform3DController(sRuntimeInstance **)
// FUNCTION: KERNEL 0x10004140 sTransform3DController::GetClassID
// FUNCTION: KERNEL 0x10004150 sTransform3DController::IsKindOf
// FUNCTION: KERNEL 0x10004190 sTransform3DController::Clone
// FUNCTION: KERNEL 0x100041d0 sTransform3DController::ComputeValue
// FUNCTION: KERNEL 0x100041e0 sKeyController::~sKeyController (= byte/float/RGBA/Transform3D/vector by ICF)
// FUNCTION: KERNEL 0x10004220 sTransform3DController::operator=
// FUNCTION: KERNEL 0x100042b0 sTransform3DController::`vector deleting destructor'
// FUNCTION: KERNEL 0x10004420 sFloatArrayController::GetClassID
// FUNCTION: KERNEL 0x10004430 sFloatArrayController::IsKindOf
// FUNCTION: KERNEL 0x10004470 sFloatArrayController::Clone
// FUNCTION: KERNEL 0x100044d0 sFloatArrayController::operator=
// FUNCTION: KERNEL 0x10004530 sFloatArrayController::`vector deleting destructor'
// FUNCTION: KERNEL 0x10001250 sBiCubicEvaluator::operator=

// ---------------------------------------------------------------------------
// The object's own code: key-framed controllers (0x10004590-0x10005cbf).
#define KMIN(a, b) ((a) < (b) ? (a) : (b))
#define KMAX(a, b) ((a) > (b) ? (a) : (b))

// FUNCTION: KERNEL 0x10004590
sKeyController::sKeyController(sRuntimeInstance **list) : sController(list)
{
    lastKey = -1;
    priority = -1;
    flags = 0;
    keyCount = 0;
    keyTimes = 0;
    keyValues = 0;
    time = 0;
    source = 0;
}

// FUNCTION: KERNEL 0x100045f0
sKeyController::sKeyController(sKeyController &other) : sController(other)
{
    keyCount = other.keyCount;
    flags = other.flags;
    keyTimes = other.keyTimes;
    keyValues = other.keyValues;
    time = 0;
    lastKey = -1;
    other.refcount++;
    source = &other;
    priority = other.priority;
}

// FUNCTION: KERNEL 0x10004670
void sKeyController::Reset()
{
    running = true;
    time = 0;
    lastKey = -1;
}

// FUNCTION: KERNEL 0x10004690
void sKeyController::Action(float dt)
{
    if (keyCount < 2)
        return;
    dt *= speed;
    float len = keyTimes[keyCount - 1];
    float end = dt < 0 ? 0 : len;
    time += dt;
    dt = KMAX(0, KMIN(time, len));     // the clamped time
    if (!_unk_0x38 || *(bool *)_unk_0x38) {
        int last = keyCount - 1;
        int k = KMAX(0, KMIN(last, lastKey));
        for (;;) {
            if (k < last && keyTimes[k] <= dt) {
                if (keyTimes[k + 1] >= dt)
                    break;
                k++;
            } else
                { k--; STAB_DO(if (k < 0) { k = 0; break; }) }     // KRN-08: a time before the first key stops at key 0
        }
        bool r = ComputeValue(k, STAB_SEL(keyTimes[k + 1] - keyTimes[k] > 0 ? (dt <= keyTimes[k] ? 0.0f : (dt - keyTimes[k]) / (keyTimes[k + 1] - keyTimes[k])) : 1.0f, (dt - keyTimes[k]) / (keyTimes[k + 1] - keyTimes[k])));     // KRN-08: no 0/0 for equal key times
        if (_unk_0x34)
            *(bool *)_unk_0x34 = r;
        lastKey = k;
    }
    if (dt == end) {
        Stop();
        if (self) {
            dt = time - end;            // time past the end
            self->Reset();
            if (dt < 0) {
                do {
                    dt += len;
                    lastKey = keyCount;
                } while (dt < 0);
            }
            while (dt > len)
                dt -= len;
            if (self->speed != 0)
                self->Action(dt / self->speed);
        }
    }
}

// FUNCTION: KERNEL 0x10004850
void sKeyController::CreateKeys(int count, char *data, int size)
{
    keyCount = count;
    keyTimes = new(__FILE__, __LINE__) float[count];
    keyValues = new(__FILE__, __LINE__) char[count * size];
    priority = data[0];
    flags = data[1];
}

// --------------------------------------------------------------------------- sFloatController
// Load data: char priority, char flags, unsigned short keyCount, then the keys
struct sFloatKey { float time; float value; };

// FUNCTION: KERNEL 0x100048e0
int sFloatController::Load(char *data, int size)
{
    if (keyValues || keyTimes)
        return 0;
    CreateKeys(*(unsigned short *)(data + 2), data, 4);
    for (int i = 0; i < keyCount; i++) {
        keyTimes[i] = ((sFloatKey *)(data + 4))[i].time;
        ((float *)keyValues)[i] = ((sFloatKey *)(data + 4))[i].value;
    }
    return keyCount * 8 + 4;
}

// FUNCTION: KERNEL 0x10004950
bool sFloatController::ComputeValue(int key, float t)
{
    float *v = (float *)keyValues;
    switch (flags & 3) {
    case 2:
        if (keyCount > 2) {
            // GetBezierCoefs written out (see the vector controller): t2 / t3 are float stores
            // before the call; cz = ((2 p0 - p1 - p1) + m0) + m1, rounded to float for cy and the sum
            float tt[2]; tt[0] = t * t; tt[1] = tt[0] * t;
            float m0, m1 = GetDefBezierTangents(v, keyCount, 1, key, &m0), p0 = v[key], p1 = v[key + 1];
            volatile float cz = m1 + (2 * p0 - p1 - p1 + m0);
            *(float *)target = (p1 - p0 - m0 - cz) * tt[0] + cz * tt[1] + m0 * t + p0;
            break;
        }
    case 0:
        *(float *)target = (v[key + 1] - v[key]) * t + v[key];
        break;
    case 1:     // K-Controllers (1) (B, FixKernelControllers): step: hold the key's value (the next one at its time)
        if (STAB_FIX(FixKernelControllers))
            *(float *)target = t >= 1.0f ? v[key + 1] : v[key];
        break;
    }
    return true;
}

// FUNCTION: KERNEL 0x10004a20
void sFloatController::Reset()
{
    sKeyController::Reset(); STAB_RET(keyCount < 1)     // KRN-09: no keys (keyValues NULL)
    if (flags & 0x80)
        *(float *)keyValues = *(float *)target;
    ComputeValue(0, 0);
}

// --------------------------------------------------------------------------- sByteController
// FUNCTION: KERNEL 0x10004a50
int sByteController::Load(char *data, int size)
{
    if (keyValues || keyTimes)
        return 0;
    CreateKeys(*(unsigned short *)(data + 2), data, 1);
    char *p = data + 4;
    for (int i = 0; i < keyCount; i++) {
        keyTimes[i] = *(float *)p;
        ((char *)keyValues)[i] = p[4];
        p += 5;
    }
    return keyCount * 5 + 4;
}

// FUNCTION: KERNEL 0x10004ab0
bool sByteController::ComputeValue(int key, float t)
{
    if (lastKey == key)
        return false;
    *(char *)target = ((char *)keyValues)[key];
    return true;
}

// FUNCTION: KERNEL 0x10004ad0
void sByteController::Reset()
{
    sKeyController::Reset(); STAB_RET(keyCount < 1)     // KRN-09
    if (flags & 0x80)
        *(char *)keyValues = *(char *)target;
    ComputeValue(0, 0);
}

// --------------------------------------------------------------------------- sVectorController
// FUNCTION: KERNEL 0x10004b00
int sVectorController::Load(char *data, int size)
{
    if (keyValues || keyTimes)
        return 0;
    CreateKeys(*(unsigned short *)(data + 2), data, 12);
    for (int i = 0; i < keyCount; i++) {
        float *v = (float *)keyValues + i * 3;
        keyTimes[i] = *(float *)(data + 4);
        v[0] = *(float *)(data + 8);
        v[1] = *(float *)(data + 12);
        v[2] = *(float *)(data + 16);
        data += 16;
    }
    return keyCount * 16 + 4;
}

// FUNCTION: KERNEL 0x10004b80
bool sVectorController::ComputeValue(int key, float t)
{
    float *v = (float *)keyValues;
    switch (flags & 3) {
    case 2:
        if (keyCount > 2) {
            float t2 = t * t;
            float t3 = t2 * t;
            float *p = v + key * 3;
            for (int i = 0; i < 3; i++, p++) {
                // GetBezierCoefs written out: inlined, our LTCG added m1 before m0 (the original m0
                // first: double rounding of cz); cz = ((2 p0 - p1 - p1) + m0) + m1 is spelled so,
                // rounded to float (volatile) as the original's spill, for cy and the result
                float m0, m1 = GetDefBezierTangents(v + i, keyCount, 3, key, &m0);
                volatile float cz = m1 + (2 * p[0] - p[3] - p[3] + m0);
                ((float *)target)[i] = cz * t3 + (p[3] - p[0] - m0 - cz) * t2 + m0 * t + p[0];
            }
            break;
        }
    case 0: {
        float *d = (float *)target;
        float *p = v + key * 3;
        d[0] = (p[3] - p[0]) * t + p[0];
        d[1] = (p[4] - p[1]) * t + p[1];
        d[2] = (p[5] - p[2]) * t + p[2];
        break;
    }
    case 1:     // K-Controllers (1) (B, FixKernelControllers): step: hold the key's value (the next one at its time)
        if (STAB_FIX(FixKernelControllers)) {
            float *d = (float *)target;
            float *p = v + (t >= 1.0f ? key + 1 : key) * 3;
            d[0] = p[0];
            d[1] = p[1];
            d[2] = p[2];
        }
        break;
    }
    return true;
}

// FUNCTION: KERNEL 0x10004ca0
void sVectorController::Reset()
{
    sKeyController::Reset(); STAB_RET(keyCount < 1)     // KRN-09
    if (flags & 0x80) {
        float *s = (float *)target;
        float *d = (float *)keyValues;
        d[0] = s[0];
        d[1] = s[1];
        d[2] = s[2];
    }
    ComputeValue(0, 0);
}

// --------------------------------------------------------------------------- sQuatController
static inline float QuatDot(Quat &a, Quat &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

// cache[4 * i]: {scale of q[i+1] (sign / sin(omega)), omega, 1 / sin(omega), 1: lerp}
// FUNCTION: KERNEL 0x10004ce0
void sQuatController::InitCacheData(int i)
{
    Quat *q = (Quat *)keyValues;
    cache[i * 4] = QuatDot(q[i], q[i + 1]);
    if (1.0f - (float)fabs(cache[i * 4]) > 1e-5f) {
        cache[i * 4 + 1] = (float)acos(fabs(cache[i * 4]));
        cache[i * 4 + 2] = 1.0f / (float)sin(cache[i * 4 + 1]);
        cache[i * 4 + 3] = 0;
        int sign = cache[i * 4] < 0 ? -1 : 1;
        cache[i * 4] = sign * cache[i * 4 + 2];
        return;
    }
    cache[i * 4 + 3] = 1.0f;
}

// FUNCTION: KERNEL 0x10004dc0
int sQuatController::Load(char *data, int size)
{
    if (keyValues || keyTimes)
        return 0;
    CreateKeys(*(unsigned short *)(data + 2), data, 16);
    delete[] cache;
    cache = new(__FILE__, __LINE__) float[STAB_SEL(keyCount > 1 ? (keyCount - 1) * 4 : 1, (keyCount - 1) * 4)];     // KRN-09: 0 keys asked for -4 floats
    for (int i = 0; i < keyCount; i++) {
        keyTimes[i] = *(float *)(data + 4);
        // x, y, z as one block copy (no reload), then keyValues is re-read for w
        VectorCopy(*(float (*)[3])((Quat *)keyValues + i), *(float (*)[3])(data + 8));
        ((Quat *)keyValues)[i].w = *(float *)(data + 20);
        if (i > 0)
            InitCacheData(i - 1);
        data += 20;
    }
    return keyCount * 20 + 4;
}

// FUNCTION: KERNEL 0x10004ea0
bool sQuatController::ComputeValue(int key, float t)
{
    Quat *q = (Quat *)keyValues + key;
    float *c = cache + key * 4;
    float s0 = 1.0f - t;
    float s1;
    if (c[3] == 0) {
        s0 = (float)sin(s0 * c[1]) * c[2];
        s1 = (float)sin(t * c[1]) * c[0];
    } else
        s1 = t;
    Quat r;
    r.x = s1 * q[1].x + s0 * q[0].x;
    r.y = s1 * q[1].y + s0 * q[0].y;
    r.z = s1 * q[1].z + s0 * q[0].z;
    r.w = s1 * q[1].w + s0 * q[0].w;
    QuatToMatrix(r, *(float (*)[3][3])target);
    return true;
}

// FUNCTION: KERNEL 0x10004f50
void sQuatController::Reset()
{
    sKeyController::Reset(); STAB_DO(if (keyCount < 2) { if (keyCount == 1 && !(flags & 0x80)) QuatToMatrix(*(Quat *)keyValues, *(float (*)[3][3])target); return; })     // KRN-09: one key: its rotation (no cache, no key 1); flag 0x80 takes the target's own
    if (flags & 0x80) {
        Quat *q = (Quat *)keyValues;
        MatrixToQuat(*(float (*)[3][3])target, *q);
        if (QuatDot(q[1], q[0]) < 0) {
            q->x = -q->x;
            q->y = -q->y;
            q->z = -q->z;
            q->w = -q->w;
        }
        InitCacheData(0);
    }
    ComputeValue(0, 0);
}

// --------------------------------------------------------------------------- sRGBAController
// FUNCTION: KERNEL 0x10004fe0
int sRGBAController::Load(char *data, int size)
{
    if (keyValues || keyTimes)
        return 0;
    CreateKeys(*(unsigned short *)(data + 2), data, 16);
    float *k = (float *)(data + 4);
    for (int i = 0; i < keyCount; i++) {
        bool scale = sCamera::MaxColor == 1.0f;
        keyTimes[i] = k[i * 2];
        unsigned int color = *(unsigned int *)&k[i * 2 + 1];
        float *v = (float *)keyValues + i * 4;
        ColorToVector(color, *(float (*)[3])v, scale);
        v[3] = (float)(color & 0xff);
        if (scale)
            v[3] *= 1.0f / 255.0f;
    }
    return keyCount * 8 + 4;
}

// FUNCTION: KERNEL 0x100050d0
bool sRGBAController::ComputeValue(int key, float t)
{
    float *p = (float *)keyValues + key * 4;
    float *d = (float *)target;
    d[0] = (p[4] - p[0]) * t + p[0];
    d[1] = (p[5] - p[1]) * t + p[1];
    d[2] = (p[6] - p[2]) * t + p[2];
    d[3] = (p[7] - p[3]) * t + p[3];
    return true;
}

// FUNCTION: KERNEL 0x10005130
void sRGBAController::Reset()
{
    sKeyController::Reset(); STAB_RET(keyCount < 1)     // KRN-09
    if (flags & 0x80) {
        VectorCopy(*(float (*)[3])keyValues, *(float (*)[3])target);
        ((float *)keyValues)[3] = ((float *)target)[3];
    }
    ComputeValue(0, 0);
}

// --------------------------------------------------------------------------- sTransform3DController
// FUNCTION: KERNEL 0x10005180
sTransform3DController::sTransform3DController(sTransform3DController &other) : sKeyController(other)
{
    for (sController *c = controllers; c; c = (sController *)c->next) {
        if (c->IsKindOf(0x19))
            c->Assign(tr.t, &tr.flag, 0);
        else if (c->IsKindOf(0x16))
            c->Assign(&tr, &tr.flag, 0);
    }
    tr = other.tr;
    pivot = other.pivot;
    post = other.post;
    length = other.length;
    other.refcount--;
    source = 0;
}

// FUNCTION: KERNEL 0x10005250
int sTransform3DController::Load(char *data, int size)
{
    priority = data[0];
    flags = data[1];
    float *f = (float *)data;
    pivot.t[0] = f[1];
    pivot.t[1] = f[2];
    pivot.t[2] = f[3];
    pivot.SetRotation(f[4], f[5], f[6], (AxisMode)0);
    post.t[0] = f[7];
    post.t[1] = f[8];
    post.t[2] = f[9];
    post.SetRotation(f[10], f[11], f[12], (AxisMode)0);
    tr.t[0] = f[13];
    tr.t[1] = f[14];
    tr.t[2] = f[15];
    tr.SetRotation(f[16], f[17], f[18], (AxisMode)0);
    length = -1.0f;
    return 0x4c;
}

#ifdef KERNEL_K1_ACTION_ORDER   // the functional build (build_kernel.py): see ActionOrder.cpp
extern "C" void ActionComposeOriginal(Transform3D *target, Transform3D *pivot, Transform3D *tr, Transform3D *post);
#endif

// FUNCTION: KERNEL 0x10005310
void sTransform3DController::Action(float dt)
{
    sController *c;
    if (length == -1.0f) {
        c = controllers;
        if (c) {
            length = ((sKeyController *)c)->keyTimes[((sKeyController *)c)->keyCount - 1];
            do {
                c->self = 0;
                c = (sController *)c->next;
            } while (c);
        } else
            length = 0;
    }
    if (controllers) {
        if (controllers->next)
            ((sController *)controllers->next)->self = self;
        else
            controllers->self = self;
    }
    for (c = controllers; c; c = (sController *)c->next)
        c->running = running;
    dt *= speed;
    for (c = controllers; c; ) {
        sController *n = (sController *)c->next;
        if (c->running)
            c->Action(dt);
        c = n;
    }
    running = controllers ? controllers->running : false;
    if ((!_unk_0x38 || *(bool *)_unk_0x38) && tr.flag) {
        // our LTCG sums rows y/z of these two header inlines in another order than the original (1 ulp
        // at 24-bit x87 precision); the functional build calls the original's order instead (ActionOrder.cpp)
#ifndef KERNEL_K1_ACTION_ORDER
        ComposeTransform(*(Transform3D *)target, pivot, tr); ComposeTransform(*(Transform3D *)target, *(Transform3D *)target, post);
#else
        ActionComposeOriginal((Transform3D *)target, &pivot, &tr, &post);
#endif
        if (_unk_0x34)
            *(bool *)_unk_0x34 = true;
    }
}

// FUNCTION: KERNEL 0x100054e0
void sTransform3DController::Reset()
{
    Transform3D save;
    if (flags & 0x80) {
        save = tr;
        pivot.Inverse(tr);
        ComposeTransform(tr, tr, *(Transform3D *)target);
        RelativeTransform(tr, tr, post);
    }
    for (sController *c = controllers; c; c = (sController *)c->next)
        c->Reset();
    sKeyController::Reset();
    if (flags & 0x80)
        tr = save;
}

// --------------------------------------------------------------------------- sFloatArrayController
// _unk_0x5c: frames (per frame: float scale, float offset, width shorts), mask (bit per float of
// the target, 8 floats per byte; 0: all), width (floats animated), frame count
#define FA_FRAMES   (*(short **)&_unk_0x5c[0])
#define FA_MASK     (*(unsigned char **)&_unk_0x5c[1])
#define FA_WIDTH    (_unk_0x5c[2])
#define FA_COUNT    (_unk_0x5c[3])

// FUNCTION: KERNEL 0x10005570
sFloatArrayController::sFloatArrayController(sRuntimeInstance **list) : sKeyController(list)
{
    FA_FRAMES = 0;
    FA_MASK = 0;
    FA_COUNT = 0;
    FA_WIDTH = 0;
}

// FUNCTION: KERNEL 0x100055e0
sFloatArrayController::sFloatArrayController(sFloatArrayController &other) : sKeyController(other)
{
    _unk_0x5c[0] = other._unk_0x5c[0];
    _unk_0x5c[1] = other._unk_0x5c[1];
    _unk_0x5c[2] = other._unk_0x5c[2];
    _unk_0x5c[3] = other._unk_0x5c[3];
}

// FUNCTION: KERNEL 0x10005620
sFloatArrayController::~sFloatArrayController()
{
    if (!source) {
        delete[] FA_FRAMES;
        delete[] FA_MASK;
    }
}

// (K1 2026-11-20: the functional fixes above added lines; this keeps the logical line numbers of
// the rest of the file, e.g. Load's new(__FILE__, __LINE__) at 760 / 764; the inlined allocator
// ignores them, so this is for the matcher's line-distance binding, not for behaviour)
#line 741
// FUNCTION: KERNEL 0x10005710
int sFloatArrayController::Load(char *data, int size)
{
    if (keyValues || keyTimes)
        return 0;
    CreateKeys(*(unsigned short *)(data + 2), data, 2);
    char *p = data + 4;
    for (int i = 0; i < keyCount; i++) {
        keyTimes[i] = *(float *)p;
        ((short *)keyValues)[i] = *(short *)(p + 4);
        p += 6;
    }
    FA_COUNT = *(int *)p;
    FA_WIDTH = *(int *)(p + 4);
    int n = (FA_WIDTH + 4) * FA_COUNT * 2;
    if (flags & 0x80) {
        *(short *)keyValues = (short)FA_COUNT;
        FA_COUNT++;
    }
    FA_FRAMES = (short *)new(__FILE__, __LINE__) char[(FA_WIDTH + 4) * FA_COUNT * 2];
    memcpy(FA_FRAMES, p + 8, n);
    int used = n + (keyCount + 2) * 6;
    if (used < size) {
        FA_MASK = new(__FILE__, __LINE__) unsigned char[size - used];
        memcpy(FA_MASK, p + n + 8, size - used);
    }
    return size;
}

// FUNCTION: KERNEL 0x10005860
bool sFloatArrayController::ComputeValue(int key, float t)
{
    unsigned short *k = (unsigned short *)keyValues + key;
    short *f0 = FA_FRAMES + k[0] * (FA_WIDTH + 4);
    short *f1 = FA_FRAMES + k[1] * (FA_WIDTH + 4);
    float s0 = *(float *)f0;
    float s1 = *(float *)f1;
    short *d0 = f0 + 4;
    short *d1 = f1 + 4;
    float off;
    if (flags & 1)
        off = ((float *)d0)[-1];
    else
        off = (((float *)d1)[-1] - ((float *)d0)[-1]) * t + ((float *)d0)[-1];
    int n = 0;
    if (FA_MASK) {
        switch (flags & 3) {
        case 0:
            for (int i = 0; n < FA_WIDTH; i++) {
                float *v = (float *)target + i * 8;
                for (unsigned char b = FA_MASK[i]; b; b >>= 1, v++)
                    if (b & 1) {
                        float a = d0[n] * s0;
                        *v = (d1[n] * s1 - a) * t + a + off;
                        n++;
                    }
            }
            return true;
        case 1:
            if (lastKey == key)
                return false;
            for (int i = 0; n < FA_WIDTH; i++) {
                float *v = (float *)target + i * 8;
                for (unsigned char b = FA_MASK[i]; b; b >>= 1, v++)
                    if (b & 1)
                        *v = d0[n++] * s0 + off;
            }
            return true;
        }
    } else {
        switch (flags & 3) {
        case 0:
            for (; n < FA_WIDTH; n++) {
                float a = d0[n] * s0;
                ((float *)target)[n] = (d1[n] * s1 - a) * t + a + off;
            }
            return true;
        case 1:
            if (lastKey == key)
                return false;
            for (; n < FA_WIDTH; n++)
                ((float *)target)[n] = d0[n] * s0 + off;
            return true;
        }
    }
    return false;
}

// FUNCTION: KERNEL 0x10005ab0
void sFloatArrayController::Reset()
{
    int width = FA_WIDTH;
    float *v = (float *)target;
    float hi = v[0];
    float lo = hi;
    short *frame = FA_FRAMES + *(unsigned short *)keyValues * (width + 4) + 4;
    sKeyController::Reset();
    if (flags & 0x80) {
        int n;
        float mid, inv;
        if (FA_MASK) {
            n = 0;
            for (int i = 0; n < FA_WIDTH; i++) {
                float *p = v + i * 8;
                for (int b = FA_MASK[i]; b; b >>= 1, p++)
                    if (b & 1) {
                        if (lo > *p)
                            lo = *p;
                        if (hi < *p)
                            hi = *p;
                        n++;
                    }
            }
            // scale first: inv divides by the STORED (float) scale, as the original (a mid-first
            // order divides by the unrounded register value: last-bit differences in the shorts)
            ((float *)frame)[-2] = (float)(((double)hi - lo) * (1.0f / 65534.0f));   // 3b: the x87 temporaries (double; DoFrame keeps PC 64)
            mid = (hi + lo) * 0.5f;
            ((float *)frame)[-1] = mid;
            inv = FaInvScale(((float *)frame)[-2]);     // K-Controllers (2, A): no NaN for a flat frame
            n = 0;
            for (int i = 0; n < FA_WIDTH; i++) {
                float *p = (float *)target + i * 8;
                for (int b = FA_MASK[i]; b; b >>= 1, p++)
                    if (b & 1)
                        frame[n++] = (short)(((double)*p - mid) * inv);
            }
        } else {
            for (float *p = v + width - 1; p >= (float *)target; p--) {
                if (lo > *p)
                    lo = *p;
                if (hi < *p)
                    hi = *p;
            }
            ((float *)frame)[-2] = (float)(((double)hi - lo) * (1.0f / 65534.0f));   // 3b: the x87 temporaries (double; DoFrame keeps PC 64)
            mid = (hi + lo) * 0.5f;
            ((float *)frame)[-1] = mid;
            inv = FaInvScale(((float *)frame)[-2]);     // K-Controllers (2, A): no NaN for a flat frame
            for (n = 0; n < FA_WIDTH; n++)
                frame[n] = (short)(((double)((float *)target)[n] - mid) * inv);
        }
    }
    ComputeValue(0, 0);
}

// ---------------------------------------------------------------------------
// More header-inline members of the scene-graph classes (Kernel.h, KERNEL_EXPORTS view).  Listed
// here, after the code, so that the controllers' __LINE__ values (332, 333, 514, 760, 764) stay.
// FUNCTION: KERNEL 0x10001f70 sTextureManager::sTextureManager
// FUNCTION: KERNEL 0x10002030 sTextureManager::~sTextureManager
// FUNCTION: KERNEL 0x10002070 sMaterial::Clone
// FUNCTION: KERNEL 0x100020b0 sMaterial::GetClassID
// FUNCTION: KERNEL 0x100020c0 sMaterial::IsKindOf
// FUNCTION: KERNEL 0x100020f0 sMaterial::GetColor
// FUNCTION: KERNEL 0x10002110 sMaterial::SetGlobalPixelShader
// FUNCTION: KERNEL 0x100022a0 sGeometry::GetClassID
// FUNCTION: KERNEL 0x100022b0 sGeometry::IsKindOf
// FUNCTION: KERNEL 0x100022e0 sGeometry::Clone
// FUNCTION: KERNEL 0x100024a0 sObject::Clone
// FUNCTION: KERNEL 0x10003400 sPointSpriteGeometry::GetClassID
// FUNCTION: KERNEL 0x10003410 sPointSpriteGeometry::IsKindOf
// FUNCTION: KERNEL 0x10003440 sPointSpriteGeometry::Clone
// Compiler-emitted code of this object without a definition of its own (K6, KERNEL_ASSESSMENT.md
// section 2.1): Kernel.h inlines, an implicit member and the closures.  Not annotated: the out-of-line
// ComposeTransform 0x10001180 / RelativeTransform 0x100011f0 and the `vector destructor iterator'
// 0x10001330 (an annotation makes ltcgmatch bind them to the wrong copies; the callers' relocations
// already bind them by inference), and the `vector constructor iterator' 0x10006a50 of Lights.
// FUNCTION: KERNEL 0x10001f50 sTexture::SetData (Kernel.h inline)
// FUNCTION: KERNEL 0x10002040 sTextureManager::SetActive (Kernel.h inline)
// FUNCTION: KERNEL 0x10002490 sGeometry `default constructor closure' (??_F)
// FUNCTION: KERNEL 0x10003480 sPointSpriteGeometry::operator= (implicit)
// FUNCTION: KERNEL 0x100034f0 sPointSpriteGeometry `default constructor closure' (??_F)

// ---------------------------------------------------------------------------
// sTransform3DController::Action in the functional build (KERNEL_K1_ACTION_ORDER, defined by
// re/tools/build_kernel.py only): its two ComposeTransform calls are one call of
// ActionComposeOriginal (ActionOrder.cpp, a plain non-/GL object), which computes them with the
// original's summation order per row (K1.md section 3; kfinal, KERNEL_ASSESSMENT.md section 9).  An
// LTCG helper or any IL added to Action crossed the link's whole-program inline budget (kernel.md
// "Session 2026-11-05 (LTCG inline budget)", margin 0): 15 MATCH functions in five TUs then inlined
// less.  A native object is not IL, and Action's own IL shrinks (one call instead of two inlines),
// so no other function changes.  The byte-level tools (ltcgmatch, the hybrid relink) compile the
// header inlines as before.
