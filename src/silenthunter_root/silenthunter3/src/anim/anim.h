// anim.h - anim.act (__FILE__ e:\...\src\anim\anim.h): AnimationObject (the key data of one
// animation), AnimationControl (plays animations on an object's sub-hierarchy).
// Keep line 27 (AnimationObjectClass::CreateInstance) and line 84 (AnimationControlClass).
#ifndef ANIM_ANIM_H
#define ANIM_ANIM_H
#include "../Kernel/Kernel.h"
#define ANIMOBJECT_CLASSID  2000
#define ANIMCONTROL_CLASSID 2001
KERNEL_API inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }  // exported by Kernel.dll; clients only inline it
class AnimationObject : public sRefTarget           // controller templates + "ID name" records
{
public:
    char *m_pData;                  // +0x28  record buffer (Load)
    int   m_nSize;                  // +0x2C
    AnimationObject(sRuntimeInstance **list);
    virtual ~AnimationObject() { if (m_pData) EngFree(m_pData); }
    virtual unsigned int GetClassID() { return ANIMOBJECT_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == ANIMOBJECT_CLASSID || sRefTarget::IsKindOf(classID); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual char *GetData(int what, int *size);
};
class AnimationObjectClass : public sRuntimeClass
{
public:
    AnimationObjectClass(char *name) : sRuntimeClass(name, 0, (RuntimeCategory)0) {}
    virtual unsigned int GetClassID() { return ANIMOBJECT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new(__FILE__, __LINE__) AnimationObject(list); }
    virtual int Load(sRuntimeInstance *inst, char *data, int size);
    virtual char *GetData(sRuntimeInstance *inst, int what, int *size);
};
struct AnimNode : public sAutoList                  // one controller of an animation
{
    sKeyController *m_pCtl;         // +0x0C
    sRefTarget     *m_pTarget;      // +0x10
    AnimNode(sAutoList **list);
    AnimNode(sAutoList **list, sKeyController *ctl, sRefTarget *target);
};
class Animation : public sRefTarget                 // one playing animation (named as its AnimationObject)
{
public:
    AnimNode       *m_pNodes;       // +0x28
    sKeyController *m_pMain;        // +0x2C  controller that gives the length
    Animation(sRuntimeInstance **list);
    virtual ~Animation();
};
class AnimationControl : public sController
{
public:
    Animation *m_pAnims;            // +0x40
    bool       m_bFirst;            // +0x44  =1 until the first Play
    AnimationControl(sRuntimeInstance **list);
    virtual ~AnimationControl();
    virtual unsigned int GetClassID() { return ANIMCONTROL_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == ANIMCONTROL_CLASSID || sController::IsKindOf(classID); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Play(char *name, int flags, float speed);            // 14
    virtual bool SetSpeed(char *animName, float speed);              // 15
    virtual bool IsPlaying();                                        // 16
    virtual bool Seek(Animation *anim, float t);                     // 17
    virtual bool Step(Animation *anim, float dt);                    // 18
    virtual void Rewind(Animation *anim);                            // 19
    virtual float GetLength(Animation *anim);                        // 20
    virtual Animation *FindAnim(char *name, bool *playing);          // 21
    sObject *FindNode(sObject *root, char *name);
    bool Overlaps(sKeyController *a, sKeyController *b);
};
// (The blank lines around here keep AnimationControlClass::CreateInstance on line 84, the
// __LINE__ value baked into the original anim.act.)
// Use: a model carries AnimationObjects (the clips) and an AnimationControl; game code sends
// Message(1, name, {flags, speed}) or calls Play to start a clip on the model's sub-objects.







class AnimationControlClass : public sRuntimeClass
{
public:
    AnimationControlClass(char *name) : sRuntimeClass(name, 0, (RuntimeCategory)0) {}
    virtual unsigned int GetClassID() { return ANIMCONTROL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new(__FILE__, __LINE__) AnimationControl(list); }
};
#endif // ANIM_ANIM_H
