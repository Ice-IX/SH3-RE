// SMicrophone.cpp - the sound listener controller "Receiver" (Sound.act, __FILE__
// .\SMicrophone.cpp; EngAlloc line 40 must stay: the //@L marker, re/tools/snd3_pad.py).
// The first microphone owns the DirectSound listener (Sound.cpp); the others only track their
// position relative to it.  re/docs/sound.md.
#include "SMicrophone.h"

ReceiverClass g_ReceiverClass;
SMicrophone *SMicrophone::primary = 0;
sAutoList *SMicrophone::list = 0;

// FUNCTION: SOUND 0x10003fe0
SMicrophone::SMicrophone(sRuntimeInstance **l, unsigned int, unsigned int) : sController(l), m_xform(false)
{
    m_vPos[0] = 0;
    m_vPos[1] = 0;
    m_vPos[2] = 0;
    m_bHasPos = false;
    if (!primary) {
        m_pListener = CreateListener();
        primary = this;
        m_bSecondary = false;
    } else {
        m_pListener = 0;
        m_bSecondary = true;
    }
    m_bEnabled = true;













    m_pHolder = new(__FILE__, __LINE__) sHolderList(&list, this); //@L40
}

// FUNCTION: SOUND 0x10003eb0
// SMicrophone::GetClassID
// FUNCTION: SOUND 0x10003ec0
// SMicrophone::IsKindOf

// FUNCTION: SOUND 0x10003ef0
// SMicrophone::GetRuntimeClass

// FUNCTION: SOUND 0x10003f00
// SMicrophone::Assign

// out = m * v + t (m: 3x3 rotation then translation).  FITTED `inline` (cl does not inline it): with a plain
// definition cl keeps MulTransform's argument in edx across the call (it knows the callee leaves edx alone).
// FUNCTION: SOUND 0x10003f30
inline void TransformPoint(float *out, float *m, float *v)
{
    float x = m[0] * v[0] + m[1] * v[1] + m[2] * v[2] + m[9];
    float y = m[3] * v[0] + m[4] * v[1] + m[5] * v[2] + m[10];
    float z = m[6] * v[0] + m[7] * v[1] + m[8] * v[2] + m[11];
    out[2] = z; out[0] = x; out[1] = y;
}

// FUNCTION: SOUND 0x10003f90
void MulTransform(Transform3D *r, Transform3D *a, Transform3D *b)
{
    TransformPoint(r->t, (float *)b, a->t);
    MatrixProduct(r->m, a->m, b->m);
}

// FUNCTION: SOUND 0x10004090
// SMicrophone::`scalar deleting destructor'
SMicrophone::~SMicrophone()
{
    if (primary == this) {
        DestroyListener();
        primary = 0;
    }
    if (m_pHolder)
        delete m_pHolder;
}

// Per frame: the primary microphone moves the DirectSound listener to its target (position x10,
// orientation from the target's world matrix, velocity = position change * 10 / dt; note that
// CSListener::SetVelocity is an empty function, so the velocity is computed but not applied) and
// commits the deferred settings.  A secondary microphone only updates m_xform = inverse(own
// world) * primary world.
// FUNCTION: SOUND 0x100040e0
void SMicrophone::Action(float dt)
{
    if (dt == 0.0f)
        return;
    if (m_bSecondary || m_pListener) {
        float *obj = (float *)target;
        if (obj) {
            if (m_bHasPos) {
                float v[3];
                v[0] = FLD(float, obj, 0x90) - m_vPos[0];
                v[1] = FLD(float, obj, 0x94) - m_vPos[1];
                v[2] = FLD(float, obj, 0x98) - m_vPos[2];
                double k = 10.0f / dt;          // double: k is kept on the x87 stack and popped (codegen-recipes item 32)
                for (int i = 0; i < 3; i++)
                    v[i] *= k;
                // FITTED (cps): the loop form (v[0], v[1] stored and reloaded; v[2] forwarded) is not attested
                if (!m_bSecondary)
                    m_pListener->SetVelocity(v);
            }
            m_vPos[0] = FLD(float, obj, 0x90);
            m_vPos[1] = FLD(float, obj, 0x94);
            m_vPos[2] = FLD(float, obj, 0x98);
            m_bHasPos = true;
            if (!m_bSecondary) {
                m_pListener->SetOrientation(FLD(float, obj, 0x74), FLD(float, obj, 0x80), FLD(float, obj, 0x8c),
                                            FLD(float, obj, 0x70), FLD(float, obj, 0x7c), FLD(float, obj, 0x88));
                m_pListener->SetPosition(m_vPos[0] * 10.0f, m_vPos[1] * 10.0f, m_vPos[2] * 10.0f);
            } else if (primary && primary->target) {
                ((Transform3D *)((char *)target + 0x6c))->Inverse(m_xform);
                MulTransform(&m_xform, &m_xform, (Transform3D *)((char *)primary->target + 0x6c));
            }
        }
        if (!m_bSecondary)
            m_pListener->Commit();
    }
}

// FUNCTION: SOUND 0x10004270
int SMicrophone::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 0:                         // rolloff factor (*p1)
        if (m_pListener)
            m_pListener->SetDistanceFactor(*(float *)p1);
        return 1;
    case 500:                       // EAX environment by name (p1: const char *)
        if (m_pListener)
            m_pListener->SetEnvironment(p1);
        return 1;
    case 1000:                      // enable / disable
        m_bEnabled = p1 != 0;
        return 1;
    case 0x4A342CBD:                // moves the remembered position by -p2 (as SoundSourceCtl)
        m_vPos[0] -= ((float *)p2)[0];
        m_vPos[1] -= ((float *)p2)[1];
        m_vPos[2] -= ((float *)p2)[2];
        return 1;
    }
    return 0;
}

// Header (SMicrophone.h), class and compiler-generated functions:
// FUNCTION: SOUND 0x10003fc0
// ReceiverClass::`scalar deleting destructor'
// FUNCTION: SOUND 0x10004310
// ReceiverClass::New
// FUNCTION: SOUND 0x1001de60
//   dynamic initializer ($E3)
