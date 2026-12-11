// SubFolow.h - keeps its object at the submarine's position, at a given height (name not
// attested: no __FILE__; the Clone and CreateInstance allocations are TRuntime.h's).
// re/docs/camerabehavior.md.
#ifndef CAMERABEHAVIOR_SUBFOLOW_H
#define CAMERABEHAVIOR_SUBFOLOW_H
#include "CBCommon.h"
#include "TRuntime.h"

class CSubFolow;
typedef TRuntime<CSubFolow, (int)0x3BD3B88C, sController, CRuntimeProps> CSubFolowBase;

class CSubFolow : public CSubFolowBase
{
public:
    float        m_fY;              // +0x48  "Y" [0.1 m] (1)
    sObject     *m_pObj;            // +0x4C  the object, set by the first Action
    sAutoPointer m_Sub;             // +0x50  the submarine (the game camera's +0x7F8)

    __forceinline CSubFolow(sRuntimeInstance **list, sObject *owner) : CSubFolowBase(list, owner) { m_fY = 1.0f; m_pObj = 0; }
    __forceinline CSubFolow(CSubFolow &other) : CSubFolowBase(other) { m_fY = other.m_fY; m_pObj = 0; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Action(float dt);
};

#include "CBScene.h"   // CamScene (ours, after the __LINE__ users)

#endif // CAMERABEHAVIOR_SUBFOLOW_H
