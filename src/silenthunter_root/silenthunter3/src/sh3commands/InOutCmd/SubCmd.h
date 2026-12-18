// SubCmd.h -- submarine command handler: engine orders, depth, weapons, crew
// reports.  It is also a MessageNet object (replicated in multiplayer games).
#ifndef SH3COMMANDS_SUBCMD_H
#define SH3COMMANDS_SUBCMD_H

#include "SubCmd_decls.h"

class SubCmd : public InOutCmd, public MsgNet::CMessage, public MsgNet::ISaveLoad
{
public:
    enum { CLASS_ID = 0x93fa548c };
    enum { NET_TYPE = 0x4c55 };

    SubCmd(sRuntimeInstance **list);
    // (destructor implicit: no vptr stores in 0x510fa0)

    INOUTCMD_ISKINDOF(SubCmd)
    virtual void Reset();
    virtual void Stop();
    virtual void Update();
    virtual void Execute(int cmd, intptr_t p1, intptr_t p2, intptr_t p3)
    {
        if (!(cmd & CMDF_CREW))
            ExecuteCmd(cmd, p1, p2, p3);
    }

    // MsgNet::IBaseObject
    virtual void *GetInterface(unsigned int iid, unsigned short role);
    virtual unsigned short GetObjectType() { return NET_TYPE; }
    virtual MsgNet::SIDNet &GetID() { return m_id; }
    virtual bool HandleMessage(MsgNet::IBaseObject *sender);
    // MsgNet::IMessage
    virtual unsigned int GetPhysicalDest() { return 2; }
    virtual void Serialize(MsgNet::CMsgStream *stream) {}
    // MsgNet::ISaveLoad
    virtual int InstantSave(MsgNet::IMessenger *messenger, char const *const file, char const *const name);

    int ExecuteCmd(int cmd, intptr_t p1, intptr_t p2, intptr_t p3);

    void ShowMessage(int type, int textID, int category, int value, bool once);
    void ShowMessageText(int type, int textID, int category, int valueTextID, bool once);
    void ShowMessage2f(int type, int textID, int category, float a, float b);
    void ShowMessageValue(int type, int textID, int category, int value);
    int  GetCrewMask();
    void CheckCrewChanges();
    void UpdateSub()
    {
        unit_Submarine *sub = g_pSubWeapon ? (unit_Submarine *)g_pSubWeapon->GetSelectionB() : 0;
        if (sub != m_sub) {
            m_sub = sub;
            m_crewMask = GetCrewMask();
        }
    }

    int  AimTorpedo(unit_Submarine *sub, int index, float speed, float depth, float gyro, float runTime, float spread);
    void ReleaseSelection();
    float ComputeSeaFloorDepth();
    float ReportDepthUnderKeel();
    void ManGun(sUnitContact *contact);
    wpn_Cannon *SelectGunCompartment(unit_Submarine *sub, int index);
    bool FireGun();
    bool GetRouteInfo(sUnitContact *unit, double *time, double *distance);
    void ReportTimeToCourseEnd();
    void ReportRangeToCourseEnd();
    void ReportTimeToTurn();
    void ReportTargetRange(bool precise, bool useSelectedOnly);
    void SelectTubes(bool on, int tube);
    bool FireTorpedo();
    void NextGunCamera();

    int   m_lastTextID;     // +0x6c
    int   m_lastValue;      // +0x70
    int   m_lastValueText;  // +0x74
    float m_repeatTimer;    // +0x78
    float m_crewTimer;      // +0x7c
    int   m_gunCamera;      // +0x80
    unit_Submarine *m_sub;       // +0x84
    bool  m_bSilentRunning; // +0x88 rigged for silent running (CGameInfo::m_bSilentRunning on Reset)
    int   m_crewMask;       // +0x8c
    MsgNet::SIDNet m_id;    // +0x90
};

// Runtime class "SubCmd" (its CreateInstance records this line: 86).


DECLARE_INOUTCMD_CLASS(SubCmd)

#endif
