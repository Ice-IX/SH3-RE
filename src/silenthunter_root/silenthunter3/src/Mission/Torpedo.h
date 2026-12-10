// Torpedo.h -- the torpedo (an engine object of the player's tubes; its class is not in our sources) and the
// tube slots, as sh3.exe's code reads them: the TDC (MisTDC.cpp), the order handler (SubCmd), the dials, the
// navigation and attack maps.  Slot and member names are ours.
#ifndef MISSION_TORPEDO_H
#define MISSION_TORPEDO_H
#include "../Kernel/Kernel.h"

struct STorpedoTarget;          // SubCmd's firing solution (sh3commands/InOutCmd/SubCmd_decls.h)
struct STorpWire;

// The torpedo: an sRefTarget (its controller list receives the GameInfoTorpedo); class 0xb383d103 is a
// wire-guided / pattern-running one.  The getters / setters pair up: 0x78/0x7c, 0x80/0x84, 0x88/0x8c, 0x90/0x94.
class CTorpedo : public sRefTarget
{
public:
    virtual void _v2c(); virtual void _v30(); virtual void _v34(); virtual void _v38();
    virtual void _v3c(); virtual void _v40(); virtual void _v44(); virtual void _v48();
    virtual void _v4c(); virtual void _v50(); virtual void _v54(); virtual void _v58();
    virtual void _v5c(); virtual void _v60(); virtual void _v64(); virtual void _v68();
    virtual void _v6c();
    virtual void SetSpeedSetting(float v);          // +70
    virtual void _v74();
    virtual float GetRunLength();                   // +78 first leg (pattern torpedoes)
    virtual void SetDepth(float v);                 // +7c
    virtual float GetPatternCourse();               // +80 degrees
    virtual void SetSpread(float v);                // +84
    virtual float GetLegLength();                   // +88
    virtual void SetParam8c(float v);               // +8c
    virtual float GetTurnAngle();                   // +90 degrees
    virtual void SetParam94(float v);               // +94
    char _t28[0xa0 - 0x28];
    STorpedoTarget* m_pTarget;  // +a0 the firing solution it was launched with (SubCmd)
    char _ta4[0xa8 - 0xa4];
    int m_type;                 // +a8 string id - 0x3d4
    char _tac[0xbc - 0xac];
    float m_fSpeed;             // +bc
    char _tc0[0xc4 - 0xc0];
    int m_nSpeeds;              // +c4
    int m_nSpeedSetting;        // +c8
    float* m_pSpeeds;           // +cc pairs {speed, range}
    char _td0[0xe8 - 0xd0];
    STorpWire* m_pWire;         // +e8
    char _tec[0xf0 - 0xec];
    float m_fSpreadAngle;       // +f0 degrees
    char _tf4[0x120 - 0xf4];
    float m_fLegSpacing;        // +120
};

struct STorpWire {
    char _w[0x24];
    bool m_bActive;             // +24
};

// A tube of the CTubeSystem (MisEvTrigObj.h).
struct STube {
    CTorpedo* m_pTorpedo;       // +00
    bool m_bOpen;               // +04
    char _s05[0x14 - 0x05];
    float m_fAngle;             // +14 < 0 for stern tubes
    char _s18[0x28 - 0x18];
    float m_fReload;            // +28
    bool m_b2c;                 // +2c (selects message 0x289 instead of 0x298 while reloading, SubCmd)
    char _s2d[0x30 - 0x2d];
    float m_fFlooding;          // +30
    char _s34[0x38 - 0x34];
};

#endif
