// MisFight_views.h -- the views (of engine objects, controllers and unit data) shared by MisFight.cpp and the
// two TUs split from it, CrewAI.cpp and ContactSettings.cpp (each had its own copy). Only the members used.
#ifndef MISSION_MISFIGHT_VIEWS_H
#define MISSION_MISFIGHT_VIEWS_H

// The unit's object as seen by the crew AI (CCrewAI::m_pHandler+0x84).
struct SCrewObjNode { char _a[0x20]; sRuntimeInstance* m_pSubObjects; char _b[0xa0 - 0x24]; sRuntimeInstance* m_pParts; };

struct SCrewObj { char _a[0x2c]; SCrewObjNode* m_pNode; };

struct SSideInfo { char _a[0x5c]; int m_nSide; };

struct SSensorRoot { char _a[0x28]; SSideInfo* m_pSide; };

// Steering interface of the unit (crew unit +0x84 -> +0x118 handler's +0x84).
struct SHelm {
    virtual void _v00(); virtual void _v04(); virtual void _v08();
    virtual void SetRudder(int mode, float rate, int flags);     // +0c
};

// Damage model of the player's boat (crew unit object), as read by the attack task.
struct SCompDamageNode { char _a[0xa4]; float* m_pDamage; };        // +a4 (a compartment's damage node; not gameinfo_decls.h's SDamageNode)

struct SCompartment { char _a[0x10]; SCompDamageNode* m_pNode; char _b[0x20 - 0x14]; };

struct SDamageUnit {
    char _a[0x2d4];
    SCompDamageNode* m_pEngines[2];     // +2d4, +2d8
    char _b[0x320 - 0x2dc];
    SCompartment* m_pCompartments;  // +320
    int m_nCompartments;            // +324
    char _c[0x37c - 0x328];
    float** m_ppFlooding;           // +37c
};

struct SRouteWaypoint : public CEarthCoords {
    char _a[0x28 - 0x20];
    int m_nBranch;                  // +28 alternative next waypoint, -1 = none
    int m_nBranchChance;            // +2c percent
};

struct SRouteUnit : public CEarthCoords {   // the player's CUnit (CWaypointList at +0x20)
    char _a[0x28 - 0x20];
    SRouteWaypoint** m_ppWaypoints; // +28
    int m_nWaypoints;               // +2c
    char _b[0x34 - 0x30];
    int m_nNextWaypoint;            // +34
    char _c[0x78 - 0x38];
    float m_fHeading;               // +78
};

struct SRouteOwner { char _a[0x28]; SRouteUnit* m_pUnit; };

struct SAircraftView {              // an aircraft controller (class 0x3880b761)
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60();
    virtual float GetVisibility();  // +64
};

struct SAirWatch {
    char _a[0x10];
    SAircraftView* m_pCtl;          // +10
};

struct SAirBaseInfo {
    char _a[0x5c];
    int m_nSide;                    // +5c
};

struct SAirBaseList {
    char _a[0x88];
    SAirBaseInfo* m_pDefault;       // +88
    char _b[0x1b8 - 0x8c];
    SAirBaseInfo* m_pBases[32];     // +1b8
};

// Probability bookkeeping of the air-strike logic (fields of CMisUnitsConfig).
struct SAirStrikeOdds {
    char _a[0x5c];
    float m_fEnemyOdds;             // +5c
    float m_fFriendlyOdds;          // +60
    char _b[0x2c2c - 0x64];
    bool m_bServer;                 // +2c2c

    void OnRadioMessageSent();
    void OnContactReported();
    // 0x4bee10 is CMisUnitsConfig::UpdateAirStrikeOdds (MisFight.h)
};

struct SDetectorView {
    char _a[0x1a4];
    unsigned int m_nDetectFlags;    // +1a4
};

//////////////////////////////////////////////////////////////////////////////
// Weapon stations: per-frame update
//////////////////////////////////////////////////////////////////////////////
struct SUnitDataView { char _a[0x78]; int m_nSpeed; };

struct SRefNode : public sAutoList { sController* m_pCtl; };     // +0c

struct SCtlList : public sController {                           // the unit's sensor controller
    virtual void _v38(); virtual void _v3c(); virtual void _v40();
    virtual sAutoList* GetTargets();                             // +44
};

// Views used by EvaluateTarget (weapon controller and the controllers of the units around).
struct SWeaponArc { float m_fFrom, m_fTo; };

struct SWeaponMount {               // CWeaponCtl as seen by EvaluateTarget
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40();
    virtual void GetTraverse(float* from, float* to, bool* full);   // +44
    virtual void _v48(); virtual void _v4c();
    virtual bool CanFireAt(float bearing);                          // +50
    char _a[0x48 - 0x04];
    unsigned char m_nTargetMask;    // +48 target classes the weapon may engage
    char _b[0x54 - 0x49];
    float m_fMaxRange;              // +54
    float m_fMinElevation;          // +58
    float m_fMaxElevation;          // +5c
    char _c[0x68 - 0x60];
    float m_fBallistic;             // +68
    char _d[0x74 - 0x6c];
    float m_fMuzzleSpeed;           // +74 0 = not ready
    char _e[0x80 - 0x78];
    float m_fElevation;             // +80
    char _f[0x9c - 0x84];
    SWeaponArc* m_pElevArcs;        // +9c
    int m_nElevArcs;                // +a0
    SWeaponArc* m_pBearingArcs;     // +a4
    int m_nBearingArcs;             // +a8
};

struct SShipShape {                 // +2c->+28 of a ship controller: hull extents
    char _a[0x74];
    float m_fTop;                   // +74
    char _b[0x80 - 0x78];
    float m_fBottom;                // +80
};

struct SShipData {                  // +2c of a ship controller
    char _a[0x28];
    SShipShape* m_pShape;           // +28
    char _b[0x60 - 0x2c];
    float m_fDraught;               // +60
    char _c[0x90 - 0x64];
    float m_vPos[3];                // +90
};

struct SDeckObject {                // one of the 6 superstructure parts (+0x4a0)
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64(); virtual void _v68(); virtual void _v6c();
    virtual float GetHeight(int part);                              // +70
};

struct SShipCtl {                   // sController of a ship as seen by EvaluateTarget
    virtual void _v00(); virtual void _v04();
    virtual bool IsKindOf(unsigned int id);                         // +08
    char _a[0x2c - 0x04];
    SShipData* m_pData;             // +2c
    char _b[0x94 - 0x30];
    float m_fBeam;                  // +94
    char _c[0xac - 0x98];
    float m_fLength;                // +ac
    float m_vPos[3];                // +b0
    char _d[0x124 - 0xbc];
    float m_fMinCover;              // +124  (lower bound of the cover width: 0x4c08f8)
    char _e[0x12c - 0x128];
    float m_fCoverScale;            // +12c
    CEarthCoords* m_pUnit;          // +130 the ship's CUnit (its position first)
    char _f[0x188 - 0x134];
    float m_fCoverScale2;           // +188
    float m_fMinCover2;             // +18c  (lower bound, 0x4c0d38)
    char _g[0x4a0 - 0x190];
    SDeckObject* m_pDeck[6];        // +4a0
};

struct SRefNodeEx { char _a[0x04]; SRefNodeEx* m_pNext; char _b[0x0c - 0x08]; SShipCtl* m_pCtl; };

struct STerrainProbe {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38();
    virtual int Intersect(float* from, float len, struct STerrainRay* ray);   // +3c
};

struct STerrainRay {                // Kernel sRayTracingParams (0x28 bytes)
    void* m_pFilter;                // +00
    float m_org[3];                 // +04
    float m_dir[3];                 // +10
    float m_tmin;                   // +1c
    float m_tmax;                   // +20
    void* m_pHit;                   // +24
};

struct SSimTerrain { char _a[0x818]; STerrainProbe* m_pTerrain; };

struct SAimTargetInfo { char _a[8]; int m_nType; };

struct SAimTarget {
    virtual void Refresh();
    char _a[0x10 - 4];
    SAimTargetInfo* m_pInfo;        // +10
    float m_fIntegrity;             // +14
};

struct SDiveAlarm { char _a[0x2c]; int m_bSurfaced; char _b[0x34 - 0x30]; int m_nState; };

struct SAlarmSource { char _a[0x28]; SDiveAlarm* m_pAlarm; };

//////////////////////////////////////////////////////////////////////////////
// Gun crews: the gun controllers of the unit (sObject+0x2bc list)
//////////////////////////////////////////////////////////////////////////////
struct SGunCtl {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64();
    virtual bool CanAim(float bearing, float tolerance);   // +68
    virtual void _v6c(); virtual void _v70();
    virtual void SetTarget(float* pos, float* velocity);    // +74
    virtual void SetAimParams(float* params);               // +78
    virtual void SetElevation(float e);                     // +7c
    virtual void SetBearing(float b);                       // +80
    virtual void _v84(); virtual void _v88();
    virtual void SelectAmmo(int type);                      // +8c 0 armour piercing, 1 high explosive
    virtual void SetFuze(float t);                          // +90 AA shell fuze distance
    virtual void Fire(int n, int a, int b, int c);          // +94
    char _a[0xcc - 4];
    float m_fRestElevation;         // +cc
    char _a2[0xd4 - 0xd0];
    float m_fBearingError;          // +d4 radians
    char _b[0xe8 - 0xd8];
    float m_fRestBearing;           // +e8
    char _b2[0xf0 - 0xec];
    float m_fElevationError;        // +f0 radians
    char _c[0x130 - 0xf4];
    unsigned int m_nFlags;          // +130 bit 1: manual
    int m_nType;                    // +134 0 deck gun, 1 AA gun
    char _c2[0x13c - 0x138];
    int m_nAmmoAP;                  // +13c
    char _c3[0x144 - 0x140];
    int m_nAmmoHE;                  // +144
    char _c4[0x16c - 0x148];
    float m_fReload;                // +16c
    char _c5[0x17c - 0x170];
    int m_bReady;                   // +17c
    char _c6[0x184 - 0x180];
    float m_fTraverse;              // +184
    char _d[0x19c - 0x188];
    int m_n19c;                     // +19c
    char _e[0x1cc - 0x1a0];
    float m_aim[6];                 // +1cc
    float m_lead[3];                // +1e4
};

struct SGunNode { char _a[4]; SGunNode* m_pNext; char _b[4]; SGunCtl* m_pGun; };

struct SCrewUnitView {
    char _a[0x130];
    CEarthCoords* m_pPos;           // +130
    char _b[0x2bc - 0x134];
    SGunNode* m_pGuns;              // +2bc
};

struct SWeaponState {               // SWeaponSystem tail
    char _a[0x204];
    float m_fCrew[10];              // +204
    float m_fReady[10];             // +22c
};

struct SWeaponCtlView { char _a[0x48]; int m_nKind; char _b[0x70 - 0x4c]; float m_fManTime; };

// The tracked unit's controller (sUnitContact::m_pUnit's CTypeID::m_lTypeID) as the gun crews' sAutoPointer
// sees it: +f8 the target they aim at.
struct SContactUnitObj { char _a[0xf8]; sRefTarget* m_pTarget; };

// Aim point of the target sub-object and its speed (vtable of SAimTarget::m_pInfo).
struct SAimInfoV {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18();
    virtual float* GetAimPoint();               // +1c
    virtual float GetSpeed(int mode);           // +20
};

struct SAimSweeper { virtual void _v00(); virtual void Sweep(void* list, void* cb, void* ctx); };

struct SDeckGunObj {
    char _a[0x2c];
    void* m_pTargets;               // +2c
    char _b[0x8c - 0x30];
    Transform3D m_xform;            // +8c
    char _c[0x180 - 0x8c - sizeof(Transform3D)];
    float m_fElevBase;              // +180
    char _d[0x188 - 0x184];
    float m_fSpread;                // +188
    char _e[0x198 - 0x18c];
    float m_fElevNear;              // +198
    char _f[0x1ac - 0x19c];
    float m_fElevFar;               // +1ac
};

struct SStationCtl {             // weapon controller seen by the torpedo-room orders
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48();
    virtual void SetAngle(float a);   // +4c
    char _a[0x48 - 4];
    int m_nKind;                      // +48 8: torpedo tube
    char _b[0x74 - 0x4c];
    float m_fOffset;                  // +74
};

#endif
