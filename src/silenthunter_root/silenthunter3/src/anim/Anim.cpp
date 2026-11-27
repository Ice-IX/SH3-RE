// Anim.cpp - anim.act (__FILE__ .\Anim.cpp), see anim.h, re/docs/anim.md.  EngAlloc lines 19-128 (keep)
#include <string.h>
#include "anim.h"
inline void __cdecl operator delete(void *p);
inline void *__cdecl operator new[](unsigned int size, char const *file, int line);
AnimationObjectClass g_AnimationObjectFactory("AnimationObject");
AnimationControlClass g_AnimationControlFactory("AnimationControl");
static unsigned char s_NumBits[256] = { 1 };    // bits set per byte; [0] != 0: not built yet
static void AddBits(unsigned char &n, int j) { for (; j; j >>= 1) n += j & 1; }   // Overlaps' bit-count helper
#define Prio(c) ((char *)&((sKeyController *)(c))->_unk_0x59)
// The constructors and destructors are out of line: with /Ob2 they are still inlined into CreateInstance / the deleting destructors, and they place the vftables (re/docs/anim.md).
#include "../Stability/Stability.h"

STAB_SWITCH(FixAnimationEndDetection, 1)
// FUNCTION: ANIM 0x10001010
sRuntimeClass *AnimationObject::GetRuntimeClass() { return &g_AnimationObjectFactory; }
AnimationObject::AnimationObject(sRuntimeInstance **list) : sRefTarget(list) { m_pData = NULL; m_nSize = 0; }
// FUNCTION: ANIM 0x10001060
char *AnimationObject::GetData(int what, int *size)
{
    char *p = (char *)EngAlloc(m_nSize, __FILE__, __LINE__);
    memcpy(p, m_pData, m_nSize);
    if (size)
        *size = m_nSize;
    return p;
}
// FUNCTION: ANIM 0x10001690
int AnimationObjectClass::Load(sRuntimeInstance *inst, char *data, int size)
{
    AnimationObject *obj = (AnimationObject *)inst;
    delete obj->m_pData; delete obj->name;
    obj->m_nSize = size;
    obj->m_pData = new(__FILE__, __LINE__) char[size];
    memcpy(obj->m_pData, data, size);
    STAB_DO(int k = 4; while (k < size && obj->m_pData[k]) k++; if (k >= size) { obj->name = new(__FILE__, __LINE__) char[1]; obj->name[0] = 0; return size; }) obj->name = new(__FILE__, __LINE__) char[strlen(obj->m_pData + 4) + 1];   // COL-97: a block shorter than 5 bytes or without a terminated name: empty name
    strcpy(obj->name, obj->m_pData + 4);
    return size;
}
// FUNCTION: ANIM 0x100010b0
char *AnimationObjectClass::GetData(sRuntimeInstance *inst, int what, int *size)
{
    AnimationObject *obj = (AnimationObject *)inst;
    char *p = (char *)EngAlloc(obj->m_nSize, __FILE__, __LINE__);
    memcpy(p, obj->m_pData, obj->m_nSize);
    if (size)
        *size = obj->m_nSize;
    return p;
}
// FUNCTION: ANIM 0x10001100
sRuntimeClass *AnimationControl::GetRuntimeClass() { return &g_AnimationControlFactory; }
AnimationControl::AnimationControl(sRuntimeInstance **list) : sController(list) { m_pAnims = NULL; m_bFirst = true; running = true; }
// Play builds an Animation on first use: each record {ID[2], name} of the AnimationObject names a
// template controller (by ID) that is cloned onto the sub-object whose name contains "<name>".
// Then every controller of the animation is restarted, resolving overlaps with running ones.
// Play(name, flags, speed): see re/docs/anim.md (flags 1 loop, 2 stop overlapping, 4 keep link)
// FUNCTION: ANIM 0x10001760
int AnimationControl::Play(char *name, int flags, float speed)
{
    Animation *anim;
    char *p;
    AnimationObject *obj;
    unsigned int len;
    if (!target)
        return 0;
    if (!name) {
        for (Animation *a = m_pAnims; a; a = (Animation *)a->next)
            for (AnimNode *n = a->m_pNodes; n && n->m_pCtl->running; ) {
                for (; n; n = (AnimNode *)n->next)
                    if (flags & 2) n->m_pCtl->Stop(); else n->m_pCtl->self = NULL;
            }
        return 1;
    }
    anim = (Animation *)m_pAnims->FindByName(name);
    if (!anim) {
        for (obj = (AnimationObject *)sRuntimeInstance::globallist; obj; obj = (AnimationObject *)obj->next)
            if (obj->IsKindOf(ANIMOBJECT_CLASSID) && !strcmp(obj->name, name))
                break;
        if (!obj)
            return 0;
        // data: 4 bytes, the object name, then the records (8-byte ID, name, NUL)
        anim = new(__FILE__, __LINE__) Animation((sRuntimeInstance **)&m_pAnims);
        anim->name = new(__FILE__, __LINE__) char[strlen(name) + 1];
        strcpy(anim->name, name);
        for (p = obj->m_pData + strlen(obj->name) + 5; p < obj->m_pData + obj->m_nSize; p += len + 9) {
            STAB_DO(char *e = obj->m_pData + obj->m_nSize; char *q = p + 8; while (q < e && *q) q++; if (q >= e) break) len = strlen(p + 8);   // COL-97: a record running past the block ends the walk
            if (p[8] == '!' && p[len + 7] == '!') {
                Animation *sub = (Animation *)m_pAnims->FindByName(p + 8);
                if (!sub) {
                    // a "!name!" record drives a parameter animation, created on first use





                    sub = new(__FILE__, __LINE__) Animation((sRuntimeInstance **)&m_pAnims);
                    sub->name = new(__FILE__, __LINE__) char[len + 1];
                    strcpy(sub->name, p + 8);
                }
                sRuntimeInstance *t = obj->controllers->FindBypID((unsigned int *)p, 0);
                if (!t)
                    continue;
                sKeyController *c = (sKeyController *)t->Clone(); c->Assign(&sub->ID[1], NULL, NULL);
                new(__FILE__, __LINE__) AnimNode((sAutoList **)&anim->m_pNodes, c, this);
                c->Link((sAutoList **)&controllers);
                c->Stop();
                sub->m_pMain = c;
            } else {
                char buf[100] = "<";
                if (len >= 98)
                    continue;
                strcat(buf, p + 8);
                strcat(buf, ">");
                sKeyController *c = (sKeyController *)obj->controllers->FindBypID((unsigned int *)p, 0);
                if (!c)
                    continue;
                sObject *o = FindNode((sObject *)target, buf);
                if (!o)
                    continue;
                int type = *Prio(c);   // the template's +0x59 byte: what it drives (4 transform, 5 vertices, 6 texture coords, 7 visibility); Play also uses it as a chain counter
                switch (type) {
                case 4: c = (sKeyController *)c->Clone(); c->Assign(&o->local, &o->local.flag, NULL); break;
                case 5: STAB_DO(if (!o->geometry) continue) if (o->geometry) { c = (sKeyController *)c->Clone(); c->Assign(o->geometry->vertices, (bool *)&o->geometry->_unk_0xa4, NULL); } break;
                case 6: STAB_DO(if (!o->geometry) continue) if (o->geometry) { c = (sKeyController *)c->Clone(); c->Assign(o->geometry->texCoords, NULL, NULL); } break;   // COL-55: no geometry: skipped like an unknown type (not the template linked into NULL->controllers)
                case 7: c = (sKeyController *)c->Clone(); c->Assign(&o->visible, NULL, NULL); break;
                default: continue;
                }
                // vertex and texture-coordinate controllers live on the geometry, the others
                // on the sub-object; a parameter-group controller (class 0x17) is never the
                // main one when another is available
                AnimNode *n = new(__FILE__, __LINE__) AnimNode((sAutoList **)&anim->m_pNodes);
                sRefTarget *dst = o;
                if (type == 5 || type == 6)
                    dst = o->geometry;
                n->m_pTarget = dst;
                n->m_pCtl = c;
                c->Link((sAutoList **)&dst->controllers);
                c->Stop();
                if (!anim->m_pMain || anim->m_pMain->IsKindOf(0x17))
                    anim->m_pMain = c;
            }
        }
    }
    // Start the controllers.  flags & 2: stop any running controller that overlaps (same target
    // and channels).  Otherwise the new controller is queued behind the overlapping one through
    // the `self` link (the controller to continue with when one ends); the +0x59 bytes are
    // lowered by 10 to mark the chain while it is walked, then restored.  flags & 1 loops (self =
    // itself), flags & 4 keeps an existing link, else the link is cleared.  `length` is
    // computed but not used (as in the original).
    float length = 0;
    for (AnimNode *n = anim->m_pNodes; n; n = (AnimNode *)n->next) {
        if (!n->m_pTarget)
            continue;
        sKeyController *c = n->m_pCtl;
        c->speed = speed;
        sKeyController *o;
        if (flags & 2) {
            for (o = (sKeyController *)n->m_pTarget->controllers; o; o = (sKeyController *)o->next)
                if (o->running && Overlaps(o, c))
                    o->Stop();
        } else {
            for (o = (sKeyController *)n->m_pTarget->controllers; o; o = (sKeyController *)o->next)
                if (o->running && Overlaps(o, c))
                    break;
            if (o) {
                char *prio = Prio(o);
                *prio -= 10;
                sKeyController *q = o;
                while (q->self && *Prio(q->self) >= 0) {
                    *Prio(q->self) -= 10;
                    q = (sKeyController *)q->self;
                }
                q->self = c;
                while (*prio < 0) {
                    *prio += 10;
                    o = (sKeyController *)o->self;
                    prio = Prio(o);
                }
                goto chained;
            }
        }
        c->Reset();
    chained:
        if (flags & 1)
            c->self = c;
        else if (!(flags & 4))
            c->self = NULL;
        if (m_bFirst && *(signed char *)&c->_unk_0x58 < 0 && c->keyCount > 0 && length < c->keyTimes[1])
            length = c->keyTimes[1];
    }
    m_bFirst = false;
    return 1;
}

// The built animation of that name (NULL if it has no controllers).  `playing` is set from a
// before the NULL test, as the original does.
// FUNCTION: ANIM 0x10001140
Animation *AnimationControl::FindAnim(char *animName, bool *playing)
{
    if (playing)
        *playing = true;
    if (!animName)
        return NULL;
    Animation *a = (Animation *)m_pAnims->FindByName(animName);
    if (playing)
        *playing = STAB_SEL(a && a->m_pNodes != NULL, a->m_pNodes != NULL);   // COL-54: unknown name (a == NULL)
    if (a && !a->m_pNodes)
        return NULL;
    return a;
}
// FUNCTION: ANIM 0x10001180
bool AnimationControl::IsPlaying()
{
    Animation *a;
    // COL-83 (B, FixAnimationEndDetection): an animation without parts (a "!name!" parameter animation, or one
    // whose tracks match no part of the model) is not playing; the original counts it as playing for ever, so
    // the character's queued animations never start and "wait for the animation end" states never leave
    const bool skipEmpty = STAB_FIX(FixAnimationEndDetection);
    for (a = m_pAnims; a; a = (Animation *)a->next)
        if (a->m_pNodes ? a->m_pNodes->m_pCtl->running : !skipEmpty)
            break;
    return a ? true : false;
}
// Seek / Step / Rewind act on every controller of the animation directly: Seek = reset and run
// to time t, Step = advance by dt, Rewind = reset; each leaves the controllers stopped.  The
// controller field +0x38 (meaning not established) is cleared for the call and restored.
// FUNCTION: ANIM 0x100011b0
bool AnimationControl::Seek(Animation *anim, float t)
{
    if (!anim)
        return false;
    for (AnimNode *n = anim->m_pNodes; n; n = (AnimNode *)n->next)
        if (n->m_pTarget) {
            int save = n->m_pCtl->_unk_0x38;
            n->m_pCtl->_unk_0x38 = 0;
            n->m_pCtl->Reset();
            n->m_pCtl->Action(t);
            n->m_pCtl->Stop();
            n->m_pCtl->_unk_0x38 = save;
        }
    return true;
}
// FUNCTION: ANIM 0x10001220
bool AnimationControl::Step(Animation *anim, float dt)
{
    if (!anim)
        return false;
    for (AnimNode *n = anim->m_pNodes; n; n = (AnimNode *)n->next)
        if (n->m_pTarget) {
            int save = n->m_pCtl->_unk_0x38;
            n->m_pCtl->_unk_0x38 = 0;
            n->m_pCtl->running = true;
            n->m_pCtl->Action(dt);
            n->m_pCtl->Stop();
            n->m_pCtl->_unk_0x38 = save;
        }
    return true;
}
// FUNCTION: ANIM 0x10001290
void AnimationControl::Rewind(Animation *anim)
{
    if (!anim)
        return;
    for (AnimNode *n = anim->m_pNodes; n; n = (AnimNode *)n->next)
        if (n->m_pTarget) {
            int save = n->m_pCtl->_unk_0x38;
            n->m_pCtl->_unk_0x38 = 0;
            n->m_pCtl->Reset();
            n->m_pCtl->_unk_0x38 = save;
        }
}
// Length = time of the main controller's last key (for a group controller, class 0x17, its
// first sub-controller's).
// FUNCTION: ANIM 0x100012d0
float AnimationControl::GetLength(Animation *anim)
{
    if (!anim)
        return 0;
    sKeyController *c = anim->m_pMain;
    if (!c)
        return 0;
    if (c->IsKindOf(0x17))
        c = (sKeyController *)c->controllers;
    if (!c)
        return 0;
    return c->keyCount ? c->keyTimes[c->keyCount - 1] : 0.0f;
}
// Playback speed of one animation, or of all running ones.  The "all" branch tests the
// controller's own `name`, not animName: that is what the original code does.
// FUNCTION: ANIM 0x10001330
bool AnimationControl::SetSpeed(char *animName, float speed)
{
    if (STAB_SEL(!animName, !name)) {   // COL-84: the "all" form is animName == NULL (not the controller's own name)
        for (Animation *a = m_pAnims; a; a = (Animation *)a->next) {
            AnimNode *n = a->m_pNodes;
            if (n && n->m_pCtl->running)
                for (; n; n = (AnimNode *)n->next)
                    n->m_pCtl->speed = speed;
        }
        return true;
    }
    Animation *a = (Animation *)m_pAnims->FindByName(animName);
    if (!a)
        return false;
    for (AnimNode *n = a->m_pNodes; n; n = (AnimNode *)n->next)
        if (n->m_pTarget)
            n->m_pCtl->speed = speed;
    return true;
}
// Depth-first search for the first object whose name contains `name` (substring match).
// FUNCTION: ANIM 0x100013b0
sObject *AnimationControl::FindNode(sObject *root, char *name)
{
    if (root) {
        if (root->name && strstr(root->name, name))
            return root;
        for (sObject *o = root->child; o; o = o->sibling) {
            sObject *r = FindNode(o, name);
            if (r)
                return r;
        }
    }
    return NULL;
}
// Messages: 1 = Play(p1 = name, p2 -> {int flags, float speed}); 2 = look the animation up
// (result unused); 3 = delete all built animations.
// FUNCTION: ANIM 0x10001410
int AnimationControl::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 1:
        return Play((char *)p1, ((int *)p2)[0], ((float *)p2)[1]);
    case 2:
        m_pAnims->FindByName((char *)p1);
        break;
    case 3:
        while (m_pAnims)
            delete m_pAnims;
        break;
    }
    return 0;
}
// Two running controllers overlap when they drive the same target and, for masked controllers (class 0x18), their channel masks share a channel within both counts.
// FUNCTION: ANIM 0x10001470
bool AnimationControl::Overlaps(sKeyController *a, sKeyController *b)
{
    if (a == b)
        return true;
    if (a->target != b->target)
        return false;
    if (!a->IsKindOf(0x18) || !b->IsKindOf(0x18))
        return true;
    if (s_NumBits[0])
        for (int i = 0; i < 256; i++) {
            s_NumBits[i] = 0;
            AddBits(s_NumBits[i], i);
        }
    unsigned char *ma = (unsigned char *)((sFloatArrayController *)a)->_unk_0x5c[1];
    unsigned char *mb = (unsigned char *)((sFloatArrayController *)b)->_unk_0x5c[1];
    if (!ma || !mb)
        return true;
    int na = ((sFloatArrayController *)a)->_unk_0x5c[2];
    int nb = ((sFloatArrayController *)b)->_unk_0x5c[2];
    while (na > 0 && nb > 0) {
        if (*ma & *mb)
            break;
        na -= s_NumBits[*ma++];
        nb -= s_NumBits[*mb++];
    }
    return na > 0 && nb > 0;
}
AnimationControl::~AnimationControl() { if (m_pAnims) sRefTarget::DeleteList((sRefTarget **)&m_pAnims); }
// FUNCTION: ANIM 0x10001560
AnimNode::AnimNode(sAutoList **list) : sAutoList(list)
{
    m_pCtl = NULL;
    m_pTarget = NULL;
}
AnimNode::AnimNode(sAutoList **list, sKeyController *ctl, sRefTarget *target) : sAutoList(list) { m_pCtl = ctl; m_pTarget = target; }
Animation::Animation(sRuntimeInstance **list) : sRefTarget(list) { m_pNodes = NULL; m_pMain = NULL; }
Animation::~Animation() { while (m_pNodes) delete m_pNodes; }

inline void __cdecl operator delete(void *p) { EngFree(p); }
inline void *__cdecl operator new[](unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }

// Header-inline members and compiler-generated functions (bound by content):
// FUNCTION: ANIM 0x10001000
//   AnimationControl::GetClassID (in-class; ICF folds AnimationControlClass::GetClassID)
// FUNCTION: ANIM 0x10001020
//   AnimationObject::GetClassID (in-class; ICF folds AnimationObjectClass::GetClassID)
// FUNCTION: ANIM 0x10001030
//   AnimationObject::IsKindOf (in-class)
// FUNCTION: ANIM 0x10001110
//   AnimationControl::IsKindOf (in-class)
// FUNCTION: ANIM 0x10001590
//   AnimationObject scalar deleting destructor
// FUNCTION: ANIM 0x100015d0
//   AnimationObjectClass::CreateInstance (in-class, anim.h line 27)
// FUNCTION: ANIM 0x10001620
//   AnimationObjectClass scalar deleting destructor (ICF: AnimationControlClass's too)
// FUNCTION: ANIM 0x10001640
//   AnimationControlClass::CreateInstance (in-class, anim.h line 84)
// FUNCTION: ANIM 0x10001720
//   AnimationControl scalar deleting destructor
// FUNCTION: ANIM 0x10001d70
//   AnimNode scalar deleting destructor
// FUNCTION: ANIM 0x10001d90
//   Animation scalar deleting destructor
