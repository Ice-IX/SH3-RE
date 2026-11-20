// Debris.cpp - the "Debris" controller (SH3Collisions.act, 0x100079f0-0x10007fc1; the image has no
// __FILE__ strings, so the file name is a reconstruction; the class name "Debris" is attested by
// its runtime class).  A debris object falls until it stops dropping, then rests for 10-20 s and
// sinks: an "obj_Hydro" splash is spawned under it, the SH3ZonesCtrl sub-object (class
// 0x1D477B17) of its geometry is randomised, and the object fades out once it is below its
// sinking depth.  The runtime class is a CRuntimeProps without properties, constructed by its
// dynamic initializer (0x10017a30); its GetClassID and ??_G are folded (ICF) with the
// controller's GetClassID and 0x10012110.
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/Utils.h"

#define DEBRIS_CLASSID      0x4D90186A
#define ZONES_CLASSID       0x1D477B17      // the SH3ZonesCtrl sub-object of a geometry
#define MSG_ZONES_GETMESH   10000           // FITTED name: returns the zones' mesh (CZonesMesh)

float RandomRange(float min, float max);    // AmmoDamageInfo.cpp
void UpdateZones(sObject *obj);             // FITTED name: 0x1000fda0 (another TU)

// FITTED: an inline copy of RandomRange (Start inlines it, Action calls the out-of-line one)
inline float RandomRangeInline(float min, float max)
{
    if (min >= max)
        return max;
    return (float)((max - min) * (Random32() * 2.3283064365386963e-10) + min);
}

// The list node by which other TUs find the debris controllers (vftable 0x100197f4).
template <class T> struct TListNode : public sAutoList     // FITTED name
{
    T *owner;                       // +0x0C
    TListNode() : sAutoList(0) { owner = 0; }
};

// The zones' mesh returned by MSG_ZONES_GETMESH (only the members used here).  // FITTED
struct CZonesMesh
{
    virtual void v0();
    virtual void v1();
    virtual void v2();
    virtual int *GetMaterial(void *src);            // 3
    virtual void v4();
    virtual void v5();
    virtual void v6();
    virtual void SetMode(int mode, int value);      // 7
    int   _pad04[3];
    int   m_n10;                    // +0x10
};

// One damage zone of the SH3ZonesCtrl object (stride 0x68).  // FITTED
struct CZone
{
    virtual void v0();
    virtual void v1();
    virtual void v2();
    virtual float SetDamage(float f, int a, int b, int c);   // 3
    char  _pad04[0x64];
};

// The SH3ZonesCtrl sub-object (only the members used here).  // FITTED
struct CZonesCtrl : public sRuntimeInstance
{
    char   _pad18[0x38 - 0x18];
    CZone *m_pZones;                // +0x38
    virtual void v9();
    virtual void v10();
    virtual int GetZoneCount();     // 11
};

// The "obj_Hydro" splash controller (only the members used here).  // FITTED
struct CHydro : public sController
{
    bool  m_bStarted;               // +0x40
    char  _pad41[0x180 - 0x41];
    float m_f180;                   // +0x180
    float m_f184;                   // +0x184
    char  _pad188[0x194 - 0x188];
    float m_fParams[2][5];          // +0x194
    sAutoList m_node;               // +0x1BC
    char  _pad1c8[0x294 - 0x1C8];
    int   m_n294;                   // +0x294
    virtual void v14(); virtual void v15(); virtual void v16(); virtual void v17();
    virtual void v18(); virtual void v19(); virtual void v20(); virtual void v21();
    virtual void Start();           // 22
};

// The "DamageEffects" controller (DamageEffects.cpp, ctor 0x10005ff0, 0xB8 bytes; only the members used here).
struct DamageEffects : public sController
{
    char _pad40[0xB8 - 0x40];
    DamageEffects(sRuntimeInstance **list, unsigned int owner, int);
};

extern sAutoList *g_DebrisList;     // 0x1002047c

// A piece of wreckage (a library object cloned by SinkingEffects).  Every Debris controller links
// itself into g_DebrisList, which is how SinkingEffects finds the available debris templates.
class Debris : public sController
{
public:
    int   m_nState;                 // +0x40  0 rising, 1 floating, 2 sinking, 3 fading out (see Action)
    bool  m_bStarted;               // +0x44
    float m_fDepth;                 // +0x48  state 0: highest height so far; then the depth (y, below 0) at which it fades
    float m_fTimer;                 // +0x4C  seconds left afloat (state 1)
    float m_fFade;                  // +0x50  opacity during the fade (1 -> 0 in one second)
    unsigned int m_nOwner;          // +0x54
    CZonesCtrl *m_pZones;           // +0x58
    TListNode<Debris> m_node;       // +0x5C

    Debris(sRuntimeInstance **list, unsigned int owner);
    Debris(Debris &other);
    virtual ~Debris() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeInstance *Clone() { return new Debris(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);

    void Start();

};

class DebrisClass : public CRuntimeProps
{
public:
    DebrisClass() { ExportClass("Debris", "Controller for object debris", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return DEBRIS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new Debris(list, id0);
    }
};

sAutoList *g_DebrisList = 0;
static sRuntimeClass *s_pHydroClass = 0;
static sRuntimeClass *s_pZonesClass = 0;
DebrisClass g_DebrisClass;

// FUNCTION: SH3COLLISIONS 0x100079f0
sRuntimeClass *Debris::GetRuntimeClass() { return &g_DebrisClass; }

// FUNCTION: SH3COLLISIONS 0x10007a00
Debris::Debris(sRuntimeInstance **list, unsigned int owner) : sController(list)
{
    m_nOwner = owner;
    m_fFade = 1.0f;
    m_node.owner = this;
    m_node.Remove();
    m_node.Link(&g_DebrisList);
    m_bStarted = false;
    m_fDepth = 0;
    m_fTimer = 0;
    m_pZones = 0;
    m_nState = 0;
    if (!s_pHydroClass)
        s_pHydroClass = sRuntimeClass::GetRuntimeClass("obj_Hydro");
    if (!s_pZonesClass)
        s_pZonesClass = sRuntimeClass::GetRuntimeClass("SH3ZonesCtrl");
}

// FUNCTION: SH3COLLISIONS 0x10007aa0
unsigned int Debris::GetClassID() { return DEBRIS_CLASSID; }

// FUNCTION: SH3COLLISIONS 0x10007ab0
bool Debris::IsKindOf(unsigned int classID) { return classID == DEBRIS_CLASSID || sController::IsKindOf(classID); }

// FUNCTION: SH3COLLISIONS 0x10007ae0
Debris::Debris(Debris &other) : sController(other)
{
    m_nOwner = other.m_nOwner;
    m_fFade = other.m_fFade;
    m_bStarted = false;
    m_fDepth = 0;
    m_fTimer = 0;
    m_pZones = 0;
    m_nState = 0;
}

// First tick: gives the debris its own damage zones (an SH3ZonesCtrl, created if the template has
// none, re-loaded from its own data so the copy is independent) and attaches an "obj_Hydro" water
// controller (the floating/splash physics of the game's hydro code) with randomized parameters,
// so each piece bobs differently.
// FUNCTION: SH3COLLISIONS 0x10007b40
void Debris::Start()
{
    sObject *obj = (sObject *)target;
    if (!obj->geometry)
        return;
    m_pZones = (CZonesCtrl *)obj->FindByID(0, ZONES_CLASSID, 0);
    if (!m_pZones && s_pZonesClass)
        m_pZones = (CZonesCtrl *)s_pZonesClass->CreateInstance(&obj->subObjects, 0, 0);
    if (m_pZones) {
        CZonesMesh *mesh = (CZonesMesh *)m_pZones->Message(MSG_ZONES_GETMESH, 0, 0);
        if (mesh && !mesh->m_n10) {
            mesh->GetMaterial((char *)obj->geometry + 0x70)[2] = 0x56;
            mesh->SetMode(0, 0);
            mesh->SetMode(1, 2);
            mesh->SetMode(0, 2);
            int size;
            char *data = m_pZones->GetData(0, &size);
            if (data) {
                m_pZones->Load(data, size);
                EngFree(data);
            }
            UpdateZones(obj);
        }
    }
    if (s_pHydroClass) {
        sRuntimeInstance **list = s_pHydroClass->category == 1001 ? (sRuntimeInstance **)&obj->_unk_0xa0
                                                                  : (sRuntimeInstance **)&obj->controllers;
        CHydro *hydro = (CHydro *)s_pHydroClass->CreateInstance(list, m_nOwner, 0);
        hydro->Assign(obj, 0, 0);
        hydro->Reset();
        hydro->m_n294 = 4;
        hydro->m_f184 = 0.5f;
        hydro->m_f180 = 0;
        for (int i = 0; i < 2; i++) {
            float *p = hydro->m_fParams[i];
            for (int k = 0; k < 3; k++) {   // lo: a float variable (0.5f - lo is folded in double, as the original 0.3999999985 shows)
                float lo = 0.1f; p[2 + k] = RandomRangeInline(0.0f, 0.5f - lo) + lo; }
            if (i == 0)
                p[0] = RandomRangeInline(0.0f, 500.0f) * 0.000984206446f + 0.492103219f;
            else
                p[0] = hydro->m_fParams[0][0] + hydro->m_fParams[0][0];
        }
        hydro->Start();
        hydro->m_bStarted = true;
        hydro->m_node.Remove();
    }
}

// The life of a piece of debris (dt in seconds; heights are world y, sea level 0):
//   0: thrown up - follow the height while it rises; at the top pick a final depth of -3..-0.5
//      and a floating time of 10..20 s (and fall through into state 1, as the original does);
//   1: floating - when the time is up, damage every zone by a random 50-100% and attach a
//      DamageEffects controller, which makes the piece sink (without zones it is just removed);
//   2: sinking - wait until it is below the chosen depth;
//   3: fade out over one second, then remove the object.
// FUNCTION: SH3COLLISIONS 0x10007d40
void Debris::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (!m_bStarted) {
        Start();
        m_fDepth = obj->world.t[1];
        m_fTimer = 0;
        m_nState = 0;
        m_bStarted = true;
    }
    switch (m_nState) {
    case 0:
        if (m_fDepth < obj->world.t[1]) {
            m_fDepth = obj->world.t[1];
        } else {
            m_fDepth = RandomRange(-3.0f, -0.5f);
            m_fTimer = RandomRange(10.0f, 20.0f);
            m_nState = 1;
        }
    case 1:
        if ((m_fTimer -= dt) < 0.0f) {
            m_nState = 2;
            m_fTimer = 0;
            if (m_pZones) {
                for (int i = 0; i < m_pZones->GetZoneCount(); i++)
                    m_pZones->m_pZones[i].SetDamage(RandomRange(0.5f, 1.0f), 1, 0, 0);
                DamageEffects *s = new DamageEffects((sRuntimeInstance **)&obj->controllers, m_nOwner, 0);
                s->Assign(obj, 0, 0);
                s->Reset();
                return;
            }
            obj->parent->RemoveChild(obj, true, true);
        }
        break;
    case 2:
        if (!(obj->local.t[1] < m_fDepth))
            break;
        m_fFade = 1.0f;
        m_nState = 3;
    case 3:
        m_fFade = dt = m_fFade - dt;
        if (dt < 0.0f)
            obj->parent->RemoveChild(obj, true, true);
        else
            utl::FadeObject(obj, dt);
        break;
    }
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x10007f30
// Debris::Clone
// FUNCTION: SH3COLLISIONS 0x10007f60
// DebrisClass::CreateInstance
// FUNCTION: SH3COLLISIONS 0x10007f90
// ??_GDebris
