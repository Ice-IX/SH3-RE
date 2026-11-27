// ShocksCollision.h - pendulums shaken by collisions (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\camera\camerabehavior\ShocksCollision.h";
// EngAlloc lines 28, 52, 71 and 94 must stay).  The listener interface and the event data are FITTED.
#ifndef CAMERABEHAVIOR_SHOCKSCOLLISION_H
#define CAMERABEHAVIOR_SHOCKSCOLLISION_H
#include "ElasticPendulum.h"
#define SHOCKSCOLLISION_CLASSID    0xFD30B623
#define MECHSHOCKSPENDULUM_CLASSID 0x723C16D7
#define COLLISIONMGR_CLASSID       0x36261551  // the collision manager
#define COLLISIONMGR_INTERFACE     0x095BC8D4  // Message ID answered with the manager's interface
#define MECHSHOCKS_MECH_GONE       0x5AB1D009  // GD-09 (new, private): CMechShocksPendulum::m_MechRef's deletion notice
struct ICollisionListener                      // vftable 0x1000e968; 0x10009700 is every default slot
{
    virtual ~ICollisionListener() {}
    virtual bool OnCollision(float *data) { return false; }
    virtual bool OnHit(float *data) { return false; }
    virtual bool OnExplosion(float *data) { return false; }
};
class CShocksCollision : public CElasticPendulum, public ICollisionListener
{
public:
    CShocksCollision(sRuntimeInstance **list, sObject *owner);
    __forceinline CShocksCollision(CShocksCollision &other) : CElasticPendulum(other) { m_fCoef = other.m_fCoef; m_pShocks = 0; m_pMgr = 0; m_pMechTarget = 0; }
    virtual ~CShocksCollision();
    virtual unsigned int GetClassID() { return SHOCKSCOLLISION_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SHOCKSCOLLISION_CLASSID || CElasticPendulum::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CShocksCollision(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool OnCollision(float *data);

    float             m_fCoef;      // +0x7C  "Coef" (0.5)
    void             *m_pMechTarget; // +0x80  the target of the mechanical controller
    sController      *m_pShocks;    // +0x84  controller 0x3657B05F of the object
    sRuntimeInstance *m_pMgr;       // +0x88  the collision manager (class 0x36261551)
    sAutoPointer      m_MgrRef;     // GD-09 (new): follows m_pMgr's lifetime (Get() == 0 once it is deleted)
};

class CRuntimeShocksCollision : public CRuntimeElasticPendulum
{
public:
    CRuntimeShocksCollision();
    virtual unsigned int GetClassID() { return SHOCKSCOLLISION_CLASSID; }
    // "ShocksCollision": an elastic pendulum (stiffer defaults: Elasticity 100, Dumper 0.9,
    // MaxAngle 90) that is kicked by the boat's collisions.  It registers with the owner's
    // collision manager; a collision of its mechanical target with an object whose damage
    // controller reports an impact pushes the pendulum away from the contact point (scaled by
    // Coef, at most 50), and the interior shock controller (0x3657B05F) adds its current shock.
    //
    // (These comment lines keep CreateInstance's EngAlloc on its original line, 52.)
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CShocksCollision(list, (sObject *)id0); }
};

class CMechShocksPendulum : public CMechPendulum, public ICollisionListener
{
public:
    CMechShocksPendulum(sRuntimeInstance **list, sObject *owner);
    CMechShocksPendulum(CMechShocksPendulum &other);
    virtual ~CMechShocksPendulum();
    virtual unsigned int GetClassID() { return MECHSHOCKSPENDULUM_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == MECHSHOCKSPENDULUM_CLASSID || CMechPendulum::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    {
        if (msg == MECHSHOCKS_MECH_GONE) {      // GD-09: m_MechRef's notice: the mechanical controller is being deleted
            m_pMech = 0;
            return 0;
        }
        return sController::Message(msg, p1, p2);
    }
    // "MechShocksPendulum": the interior camera's pendulum.  On top of CMechPendulum's sway
    // with the boat's motion, collisions (impulse, at most 7) and explosions (strength / 1e5
    // for strengths above 10000, at most 7) reported by the boat's collision manager push it
    // away from the event's position relative to the camera's place in the interior
    // (m_vLocal).  The pendulum is evaluated at m_vLocal and the object's own position is
    // restored afterwards.  (These comment lines keep Clone's EngAlloc on line 71.)
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) CMechShocksPendulum(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool OnCollision(float *data);
    virtual bool OnExplosion(float *data);

    float m_fCoef;                  // +0x8C  "Coef" (0.5)
    float m_vLocal[3];              // +0x90  the object's position in its interior's frame
    // GD-09 (new members, fixes on only): the registry the pendulum registered with and the controller that
    // owns it (the registry lives exactly as long as that controller), and a link that clears m_pMech when
    // the mechanical controller is deleted.  The destructor unregisters from the saved registry while its
    // owner lives, instead of re-finding it through m_pOwner+0x7F8 and m_pMech.
    void         *m_pReg;           // the ICollisionMgr registered with (0: not tracked)
    sAutoPointer  m_RegRef;         // the registry's owner (Get() == 0 once it is deleted)
    sAutoPointer  m_MechRef;        // m_pMech; its deletion sends MECHSHOCKS_MECH_GONE to this
    bool          m_bConvPending;   // GD-08: the first Init skipped CElasticPendulum::Init (controller not started)
};

class CRuntimeMechShocksPendulum : public CRuntimeMechPendulum
{
public:
    CRuntimeMechShocksPendulum();
    virtual unsigned int GetClassID() { return MECHSHOCKSPENDULUM_CLASSID; }
    // The runtime class "MechShocksPendulum" (category 1000): the CMechPendulum properties plus
    // "Coef".  Both runtime classes here derive from the pendulum runtime classes, so their
    // property lists start with Elasticity, Dumper and MaxAngle.
    //
    //
    //
    // (These comment lines keep CreateInstance's EngAlloc on its original line, 94.)
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CMechShocksPendulum(list, (sObject *)id0); }
};

#endif // CAMERABEHAVIOR_SHOCKSCOLLISION_H
