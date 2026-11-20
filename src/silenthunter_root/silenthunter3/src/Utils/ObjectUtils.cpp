// ObjectUtils.cpp - scene-graph helpers in namespace utl (Utils.dll 0x100027a0-0x10002c37):
// finding controllers/sub-objects, fading, hierarchy sweeps and object cloning.
#include <string.h>
#include "../Kernel/Kernel.h"
#include "utlObject.h"

// sMaterial::GetColor: a header inline of Kernel.dll that cl declines to inline (like
// Transform3D::GetColumn in Geometry.cpp): FadeObject calls [__imp_] directly and caches only
// SetColor (ebp), keeping ebx for the constant 1 (codegen-recipes.md item 1).  Kernel.h's client
// view declares it out of line; the body is never emitted here (dllimport).
__declspec(noinline) inline void sMaterial::GetColor(Quat *c)
{
    *c = *(Quat *)colorVec;
}

// Interface answered by a "clone handler" found under an object (message 0x134ec827):
// slot 0 clones `src` at `pos` and returns the object to clone further.
struct ICloneHandler
{
    virtual sObject *CloneAt(sObject *src, float *pos) = 0;
};

// Finder that asks every swept item for the interface `m_nMsg`.
struct CMsgFinder : public sVirtual
{
    unsigned int m_nMsg;    // +0x04

    virtual int Message(int msg, unsigned int p1, unsigned int p2);
};

// FUNCTION: UTILS 0x100027a0
int CMsgFinder::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (p1)
        return ((sVirtual *)p1)->Message(m_nMsg, 0, 0);
    return 0;
}

namespace utl {

// The controller of class `classID` on obj (and, if recursive, below it).
// FUNCTION: UTILS 0x100027d0
sController *FindCtl(sObject *obj, unsigned int classID, bool recursive)
{
    sController *ctl = 0;
    if (obj)
        ctl = (sController *)obj->HFindByID(0, classID, 3, recursive ? 1 : 0);
    return ctl;
}

// Depth-first search of obj and its descendants for an exact (case-sensitive) name.
// FUNCTION: UTILS 0x10002800
sObject *FindSubObjectByName(sObject *obj, char *name)
{
    if (!obj || !name || !*name)
        return 0;
    if (obj->name && !strcmp(obj->name, name))
        return obj;
    sObject *found = 0;
    for (sObject *c = obj->child; c && !found; c = c->sibling)
        found = FindSubObjectByName(c, name);
    return found;
}

// FUNCTION: UTILS 0x10002890
sObject *FindSubObjectByInstance(sObject *obj, unsigned int id)
{
    if (obj)
        return (sObject *)obj->HFindByID(id, 0, 0, 1);
    return 0;
}

} // namespace utl

// Finder used by FullHSweep: per object, asks the object itself (mode bit 1) and sweeps its
// sub-object (bit 2), controller (bit 3) and +0xA0 (bit 4) lists.
struct CFullHSweepFinder : public sVirtual
{
    sVirtual     *m_pFinder;   // +0x04
    unsigned int  m_nFlags;    // +0x08
    int           m_nMode;     // +0x0C

    CFullHSweepFinder(sVirtual *finder, unsigned int flags, int mode)
    {
        m_pFinder = finder;
        m_nFlags = flags;
        m_nMode = mode;
    }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
};

// FUNCTION: UTILS 0x100028b0
int CFullHSweepFinder::Message(int msg, unsigned int p1, unsigned int p2)
{
    sObject *obj = (sObject *)p1;
    int r;
    if ((m_nMode & 2) && (r = m_pFinder->Message(m_nFlags, p1, p2)) != 0)
        return r;
    if ((m_nMode & 4) && (r = (int)obj->subObjects->Sweep(m_pFinder, m_nFlags)) != 0)
        return r;
    if ((m_nMode & 8) && (r = (int)((sAutoList *)obj->controllers)->Sweep(m_pFinder, m_nFlags)) != 0)
        return r;
    if ((m_nMode & 0x10) && (r = (int)((sAutoList *)obj->_unk_0xa0)->Sweep(m_pFinder, m_nFlags)) != 0)
        return r;
    return 0;
}

// The object FadeObject was called on (the recursion does not follow its siblings).
static sObject *s_pFadeRoot;

namespace utl {

// Sets the alpha of every material of obj and its subtree.  A material shared with other
// geometry (refcount > 1) is first replaced by a private clone, so only this object fades.
// FUNCTION: UTILS 0x10002930
void FadeObject(sObject *obj, float alpha)
{
    if (!obj)
        return;
    if (!s_pFadeRoot)
        s_pFadeRoot = obj;
    if (obj->geometry)
    {
        for (int i = 0; i < obj->geometry->numMaterials; i++)
        {
            // a block, not `continue`: the original tests the slot in memory (cmp [ecx+esi*4],0)
            if (obj->geometry->materials[i])
            {
                if (obj->geometry->materials[i]->refcount > 1)
                    obj->geometry->ReplaceMaterial(i, (sMaterial *)obj->geometry->materials[i]->Clone());
                obj->geometry->materials[i]->_unk_0xa4 = true;
                Quat color;
                obj->geometry->materials[i]->GetColor(&color);
                color.w = alpha;
                obj->geometry->materials[i]->SetColor(&color);
            }
        }
    }
    if (obj->sibling && obj != s_pFadeRoot)
        FadeObject(obj->sibling, alpha);
    if (obj->child)
        FadeObject(obj->child, alpha);
    if (obj == s_pFadeRoot)
        s_pFadeRoot = 0;
}

} // namespace utl

// out = tr * v (rotation then translation); out may alias v.
// FUNCTION: UTILS 0x10002a30
void TransformPoint(float *out, Transform3D *tr, float *v)
{
    float x = tr->m[0][0] * v[0] + tr->m[0][1] * v[1] + tr->m[0][2] * v[2] + tr->t[0];
    float y = tr->m[1][0] * v[0] + tr->m[1][1] * v[1] + tr->m[1][2] * v[2] + tr->t[1];
    float z = tr->m[2][0] * v[0] + tr->m[2][1] * v[1] + tr->m[2][2] * v[2] + tr->t[2];
    out[2] = z;
    out[0] = x;
    out[1] = y;
}

namespace utl {

// FUNCTION: UTILS 0x10002a90
sRuntimeInstance *FullHSweep::Sweep(sObject *root, sVirtual *finder, unsigned int flags, int mode)
{
    CFullHSweepFinder f(finder, flags, mode);
    return (sRuntimeInstance *)root->HierarchySweep(&f, 0, mode & 1);
}

// Deep-copies src (with its sub-hierarchy) under `parent`, optionally at local position
// *pos.  If something in src's hierarchy answers message 0x134ec827 (a clone handler), it
// gets to substitute the object to copy first.
// FUNCTION: UTILS 0x10002b10
sObject *CloneObject(sObject *src, sObject *parent, float (*pos)[3])
{
    if (!src)
        return 0;
    float p[3];
    if (pos)
    {
        p[0] = (*pos)[0];
        p[1] = (*pos)[1];
        p[2] = (*pos)[2];
    }
    else
    {
        p[0] = src->local.t[0];
        p[1] = src->local.t[1];
        p[2] = src->local.t[2];
    }
    if (parent)
        TransformPoint(p, &parent->world, p);
    CMsgFinder f;
    f.m_nMsg = 0x134ec827;
    ICloneHandler *h = (ICloneHandler *)FullHSweep::Sweep(src, &f, 0, 0x1c);
    if (h)
    {
        src = h->CloneAt(src, p);
        if (!src)
            return 0;
    }
    sObject *obj = (sObject *)src->Clone();
    if (!obj)
        return 0;
    obj->RecCloneSubHierarchy(src);
    obj->ChangeParent(parent, false);
    if (pos)
    {
        obj->local.t[0] = (*pos)[0];
        obj->local.t[1] = (*pos)[1];
        obj->local.t[2] = (*pos)[2];
        obj->local.flag = true;
        if (parent)
            TransformPoint(obj->world.t, &parent->world, *pos);
    }
    return obj;
}

} // namespace utl

// FUNCTION: UTILS 0x10002af0
// ??_GCFullHSweepFinder@@UAEPAXI@Z (also CMsgFinder's, folded by ICF)
