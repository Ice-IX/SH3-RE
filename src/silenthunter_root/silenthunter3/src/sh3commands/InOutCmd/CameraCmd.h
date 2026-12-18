// CameraCmd.h -- command handler for the camera / view commands.
#ifndef SH3COMMANDS_CAMERACMD_H
#define SH3COMMANDS_CAMERACMD_H
#include "CameraCmd_decls.h"

class CameraCmd : public InOutCmd
{
public:
    enum { CLASS_ID = 0x386fa9d9 };
    CameraCmd(sRuntimeInstance **list);  // CameraCmd.cpp; inlined into CreateInstance (/Ob2)
    virtual ~CameraCmd() {}
    INOUTCMD_ISKINDOF(CameraCmd)
    virtual void Reset();
    virtual void Update();
    virtual void Execute(int cmd, intptr_t p1, intptr_t p2, intptr_t p3);

    int  SendZoomed(unsigned int msg, unsigned int value, unsigned int p2);
    bool IsTargetInList(sRefTarget *target, bool *beyond);
    bool SelectTarget(int cmd, sRefTarget *target, int id, sRefTarget *unit, bool post, bool flag);
    int  DoCommand(int cmd, intptr_t p1);   // the command switch

    sRuntimeInstance *m_camera;     // +0x44 camera manager
    float m_moveSpeed;              // +0x48
    float m_rotSpeed;               // +0x4C
    float m_slowFactor;             // +0x50
    bool  m_lockedView;             // +0x54
    bool  m_noAutoView;             // +0x55
    intptr_t m_cycleTarget;         // +0x58  the unit Camera_on_next/prev_unit cycled to (CycleTarget)
    int   m_lastCamera;             // +0x5C
};
inline bool CameraCmd::SelectTarget(int cmd, sRefTarget *target, int id, sRefTarget *unit, bool post, bool flag)
{   // 0x515030 (annotated in CameraCmd.cpp)
    if (!target) { intptr_t sensor = (intptr_t)CamFindTaggedObject((sObject *)unit, id); if (!sensor) return false; if (!post) return false; SH3Commands::PostCommand(cmd, sensor, 0, 0); return true; }
    struct { int id; sRefTarget *target; bool flag; bool b9; bool bA; } msg;
    msg.bA = false; msg.b9 = false; msg.id = id; msg.target = target; msg.flag = flag;
    m_camera->Message(CAMMSG_SET_TARGET, (uintptr_t)&msg, 0); return true;
}
DECLARE_INOUTCMD_CLASS(CameraCmd)

#endif
