// GameCameras.h - camera tags of CameraManager.act (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\camera\GameCameras.h"; EngAlloc lines
// 32 and 63 must stay).  A CCamUserData controller marks a library object as the behaviour
// of a camera type; the camera manager clones those objects.
#ifndef CAMERA_GAMECAMERAS_H
#define CAMERA_GAMECAMERAS_H
#include "CameraManager.h"
#include "../property/property.h"
#include "TRuntime.H"

#define CAMUSERDATA_CLASSID     0x7FD490EE
#define CAMUSERDATA_CFG_CLASSID 46791123

struct sPtrList : public sAutoList
{
    void *m_pData;                  // +0x0C
    sPtrList() : sAutoList(0) { m_pData = 0; }
    // implicit dtor: the original's ??_GsPtrList / ~CCamUserData do not store sPtrList's vftable
};

class CCamUserData : public sController
{
public:
    int      m_nCamera;             // +0x40  "Camera": camera type (enum Cam_*)
    sPtrList m_Dummy;               // +0x44  link in CCameraManager::g_pDummiesList

    CCamUserData(sRuntimeInstance **list);
    __forceinline CCamUserData(CCamUserData &other) : sController(other) { m_nCamera = other.m_nCamera; }
    virtual unsigned int GetClassID() { return CAMUSERDATA_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == CAMUSERDATA_CLASSID || sRuntimeInstance::IsKindOf(classID); }
    virtual ~CCamUserData() {}
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) CCamUserData(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
};
ENG_ASSERT_SIZE(CCamUserData, 0x54);

// The runtime class "CamUserData" (category 1002): one property, "Camera" (the camera type,
// int at +0x40).
// (The comment lines here are line-number padding: CreateInstance's EngAlloc must stay on
// line 63, as in the original object.)
//
// Camera types (the "Camera" enum, also the index into CCameraManager's 28 entries):
//   0 CommandRoomFree   1 Free             2 Periscope        3 InteriorFore
//   4 InteriorAft       5 ConningDeck      6 Binocular        7 DeckGun
//   8 RadioSonarRoom    9 FlakGun         10 A01Gun          11 A02Gun
//  12 NavigatorView    13 WeaponsOffView  14 ObjectView      15 ConningTower
//  16 ConningPeriscope 17 DeckGunZoom     18 UZO             19 RadioRoomFree
//  20 ConningTowerFree 21 HelmsmanView    22 HydrophoneView  23 RadioView
//  24 CaptainsBed      25 WatchView       26 Museum          27 ObsPeriscope
//  -1 None (the object is not a camera behaviour).
// A library object (cameras.dat) tagged with type N becomes camera type N's behaviour; the
// game switches views by activating a type through the camera manager.
//
class CRuntimeCamUserData : public CRuntimeProps
{
public:
    CRuntimeCamUserData();
    // implicit dtor: the original's ??_G does not store CRuntimeCamUserData's vftable
    virtual unsigned int GetClassID() { return CAMUSERDATA_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new(__FILE__, __LINE__) CCamUserData(list);
    }
};

// The configurator of CCamUserData controllers (exported runtime class).
typedef TConfiguratorCtl<CCamUserData, CAMUSERDATA_CFG_CLASSID, CRuntimeCamUserData> CCamUserDataCfg;

#endif // CAMERA_GAMECAMERAS_H
