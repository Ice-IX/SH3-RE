// MisSelection.h -- declarations for MisSelection.cpp (selection of a contact and of
// one of its aim points).  Views of foreign objects are minimal and local.
#ifndef MISSELECTION_H
#define MISSELECTION_H
#include "MissionBase.h"
#include "GunTargets.h"   // g_pDeckTarget, g_pAAGunTarget (defined in MisSelection.cpp)

// ---------------------------------------------------------------------------
// Minimal views of objects owned by other TUs / Kernel.
// ---------------------------------------------------------------------------
struct SelObject : public sRefTarget {      // a Kernel sObject (scene node)
    // sRefTarget+0x20 holds the list of sub-objects (controllers) of the node
    char _28[0x90 - 0x28];
    float m_pos[3];             // +90 world position
};

struct SelPointInfo {
    char _00[0x20];
    bool m_bSelectable;         // +20
    char _21[0x2c - 0x21];
    int m_id;                   // +2c
};

struct SelShape {
    virtual void _v00();
    virtual void _v04();
    virtual void _v08();
    virtual void _v0c();
    virtual void _v10();
    virtual void _v14();
    virtual void _v18();
    virtual float* GetOffset();  // +1c
};

struct SelPoint {               // 0x68 bytes, array in SelPointSet
    virtual SelPointInfo* GetInfo();
    char _04[0x10 - 0x04];
    SelShape* m_pShape;         // +10
    char _14[0x68 - 0x14];
};

struct SelPointSet : public sRefTarget {    // controller 0x1d477b17
    virtual int GetPointCount();            // +2c
    char _28[0x38 - 0x28];
    SelPoint* m_points;                     // +38
};

// Controller attached to the 3d object of a unit that may be selected.
struct SelTarget : public sRefTarget {
    SelObject* m_pObject;       // +28
    SelTarget();
    virtual ~SelTarget();
};

struct SelHolder {
    char _00[0x2c];
    SelTarget* m_pTarget;       // +2c
};

struct sUnitContact {
    char _00[0xf4];
    void* m_pUnit;              // +f4
    SelHolder* m_pHolder;       // +f8
    char _fc[0x114 - 0xfc];
    int m_114;
    int m_118;
};

struct CContactsManager {
    bool SelectContact(struct SContactUnit* unit);  // 0x4b29f0
};
extern CContactsManager* g_pContactsMgr;     // 0x5546a0

bool SendCommand(int cmd, int a, int b, int c);                           // 0x50fa20
void TransformPoint(float* out, Transform3D* matrix, float* in);          // 0x44c080 (PageGame.cpp)

// Selection_GetWorldPos writes a CEarthCoords (m_dX/m_dZ/m_fY) and normalises it (CEarthCoords::NormalizeCoords 0x4ab1e0,
// Menu/MapTools.cpp).
//
//
//
//
//
//

class CGameSim {
public:
    char _00[0xc4];
    struct CSimWorld* m_pWorld;    // +c4
};
struct CSimWorld {
    char _00[0x2240];
    char* m_pCamera;                // +2240 (origin float[3] at +0x5c)
};
extern CGameSim* g_pSim;              // 0x554a88

// ---------------------------------------------------------------------------
struct SelEntry;

struct SelNode : public sAutoList {
    SelEntry* m_pOwner;         // +0c
    SelObject* m_pObject;       // +10
    SelPoint* m_pPoint;         // +14
    SelNode(sAutoList** list) : sAutoList(list) { m_pOwner = 0; m_pObject = 0; m_pPoint = 0; }
};

struct SelEntry : public sRuntimeInstance {
    SelNode m_node;             // +18
    SelEntry(SelObject* obj, sAutoList** list);
    ~SelEntry();
};

class CMisSelection {
public:
    int m_00;
    char* m_pView;              // +04 (view object; +0x2c -> camera node, position at +0x90)
    CMisSelection(char* view, int a); void Destroy();   // 0x4b8770, 0x4b87a0
    void Update(float a, float b);
    void SelectPart(int part, float a, float b);
    int GetPart();              // 0x4b8880 (was Selection_GetPart; callers pass this in ecx)
};

#endif // MISSELECTION_H
