// MisSelection.h -- declarations for MisSelection.cpp (selection of a contact and of
// one of its aim points).
#ifndef MISSELECTION_H
#define MISSELECTION_H
#include "MissionBase.h"
#include "MisContacts.h"   // sUnitContact, CContactsManager, SelTarget (defined in MisSelection.cpp)
#include "GunTargets.h"   // g_pDeckTarget, g_pAAGunTarget (defined in MisSelection.cpp)

// An object's aim points are its damage zones: SH3Collisions' zones controller CZonesCtrl (0x1d477b17), its
// CZoneStates (the zone CZone, the type CZoneType: m_bCritical marks the selectable ones, m_nCategory is the part).
#include "../SH3Collisions/SH3ZonesCtrl.h"
#include "../SH3Collisions/SH3ZonesProps.h"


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

#include "../game/GameSim.h"          // CGameSim, g_pSim
#include "PlayerBoatCtl.h"            // the selection's view

// ---------------------------------------------------------------------------
struct SelEntry;

struct SelNode : public sAutoList {
    SelEntry* m_pOwner;         // +0c
    sObject* m_pObject;       // +10
    CZoneState* m_pPoint;       // +14 the aim point's zone
    SelNode(sAutoList** list) : sAutoList(list) { m_pOwner = 0; m_pObject = 0; m_pPoint = 0; }
};

struct SelEntry : public sRuntimeInstance {
    SelNode m_node;             // +18
    SelEntry(sObject* obj, sAutoList** list);
    ~SelEntry();
};

class CMisSelection {
public:
    class CZonesProps* m_pZones; // +00 the player boat's zones (its CZonesPropsData's)
    unit_Submarine* m_pView;    // +04 the player boat's controller (target: the boat's 3d object)
    CMisSelection(unit_Submarine* view, class CZonesProps* zones); void Destroy();   // 0x4b8770, 0x4b87a0
    void Update(float a, float b);
    void SelectPart(int part, float a, float b);
    int GetPart();              // 0x4b8880 (was Selection_GetPart; callers pass this in ecx)
};

extern sAutoList* g_FullSelNodes;   // 0x5547d4
extern SelNode* g_pAimPoint;   // 0x5547d8 (MisSelection.cpp's type: one decorated name)
extern sUnitContact* g_pHighlighted;    // 0x5547e8
extern sUnitContact* g_pSourceContact;  // 0x5547ec
extern sUnitContact* g_pAimedContact;   // 0x5547f0
extern int g_nSelPart;              // 0x53d0c8
void Selection_AddObjectTree(sAutoList** list, sObject* obj, bool onlySelectable);  // 0x4b88d0 (MisSelection.cpp's signature)
void Selection_Set(sUnitContact* c, int kind, int param);                               // 0x4b8bf0

#endif // MISSELECTION_H
