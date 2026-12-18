// Load.cpp - Kernel.dll's scene loader (__FILE__ ".\Load.cpp").  The header-inline annotations of
// this object are at the end of the file.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <direct.h>
#include <sys/stat.h>
#include <sys/utime.h>
#define KERNEL_NO_INPUT
#include "KernelImpl_Load.h"
sMaterial cEngAnswer::stdmat(0x808080ff, 0, 0, 0, 0, 0, 0, 0);
static unsigned int worldID[2] = { 1, 1 };            // ID of the root sector (0x100680d0)
static unsigned int fileVersion = 2;                           // 0x100680d8
typedef cEngAnswer::sCloneRequest sCloneRequest;
// FUNCTION: KERNEL 0x100074b0 (late-binding callbacks of sRuntimeInstance::Bind)
void __cdecl AssignBinding(sBind *b)             // attach the child once the parent is known
{
    if (*b->target)
        ((sObject *)*b->target)->AddChild((sObject *)b->user);
}
// FUNCTION: KERNEL 0x100074d0
void __cdecl CloneGeometry(sBind *b)             // a shared geometry is cloned
{
    sRefTarget *g = (sRefTarget *)*b->target;
    if (g && g->refcount) {
        *b->target = g->Clone();
        ((sRefTarget *)*b->target)->refcount++;
    }
}
// FUNCTION: KERNEL 0x10007500
cEngAnswer::cEngAnswer(int port) : cAnswer(port)
{
    stdmat.refcount++;
    pendingTex = 0;
    world = 0; root = 0;
    merging = 0; clones = 0;
    fromFile = false;
    objectList = &sObject::globallist;
    materialList = &sMaterial::globallist;
    geometryList = &sGeometry::globallist;
}
// FUNCTION: KERNEL 0x10007570
void cEngAnswer::SetWorld(sObject *w)
{
    world = w;
    sSector *s = new(__FILE__, __LINE__) sSector(world, 0, (sRuntimeInstance **)objectList);
    root = s;
    s->ID[0] = worldID[0]; s->ID[1] = worldID[1];
}
// FUNCTION: KERNEL 0x100075f0
bool cEngAnswer::CheckVersion(_iobuf *f)
{
    struct { unsigned int magic; unsigned char major, minor; short pad; int zero; } h;
    fromFile = true;
    if (fread(&h, 1, sizeof(h), f) == sizeof(h) && h.magic == 0x716d0da4 && h.major == ((unsigned char *)&fileVersion)[0]
        && h.minor == ((unsigned char *)&fileVersion)[1] && !h.zero)
        return true;
    if (WriteMessage)
        WriteMessage("Incompatible input data.\n");
    return false;
}
// FUNCTION: KERNEL 0x10007660
void cEngAnswer::Merge(char *file)
{
    merging = 1;
    Load(file);
    merging = 0;
}
// The texture "tex/<name>" (blanks become '!'): the one already loaded, else one read from
// that file.  format: MatFlag | TexFormat << 8.  0 when there is no such file or the device
// cannot take the compressed format.
// FUNCTION: KERNEL 0x10007690
sTexture *cEngAnswer::CreateTexture(char *name, unsigned int time, unsigned int format)
{
    char *p;
    strcpy(path, "tex/");
    STAB_RETV(strlen(name) + 5 > sizeof(path), 0) strcat(path, name);     // KRN-04: path[0x200]
    for (p = strchr(path, ' '); p; p = strchr(path, ' '))
        *p = '!';
    sTexture *t = Tex.GetTexture(path);
    if (!t) {
        struct _stat st;
        if (!_stat(path, &st)) {
            int size;
            char *buf;
            FILE *f = fopen(path, "rb"); STAB_RETV(!f, 0)     // KRN-04: stat succeeded, the open did not (a locked file)
            fseek(f, 0, SEEK_END);
            size = ftell(f);
            buf = new(__FILE__, __LINE__) char[size];
            fseek(f, 0, SEEK_SET);
            fread(buf, 1, size, f);
            fclose(f);
            t = NewTexture(path, buf, (MatFlag)(format & 0xff),
                           (TexFormat)(format >> 8));
            delete buf;
        }
    }
    return t;
}
// FUNCTION: KERNEL 0x10007840
void DeleteObjects(sRefTarget **list)    // empty a scene list (instances still referenced only leave it)
{
    while (*list) {
        if ((*list)->IsKindOf(5) && (*list)->refcount)
            (*list)->Remove();
        else
            delete *list;
    }
}
// A chunk of the scene stream: cmd = chunk type, sub = subtype / count, size = chunk size.
// FUNCTION: KERNEL 0x100078a0
int cEngAnswer::Answer(int cmd, int sub, int size)
{
    unsigned int *d, *id; sRuntimeClass *rc; sRuntimeInstance *o, *owner, *c; sObject *parent; sRefTarget *g;
    sMaterial *m; sTexture *t; char *p; float col[3]; int i, n, k; static sTexture *NullTextureSlot;   // 0x10077ca8 sink for an unwanted texture
    STAB_RETV(!data && cmd != 0, 0) switch (cmd) {     // KRN-14: an empty chunk has no data now (cAnswer::Load frees the previous one); only the begin/end/info chunks do not read it
    case 0:
        switch (sub) {
        case 0:                                         // begin: clear the world (unless merging)
            if (merging++ || !world) break;
            while (world->child)
                world->RemoveChild(world->child, false, true);
            DeleteObjects((sRefTarget **)objectList);
            DeleteObjects((sRefTarget **)geometryList);
            DeleteObjects((sRefTarget **)materialList);
            while (sRuntimeInstance::globallist) delete sRuntimeInstance::globallist;
            while (clones) delete clones;
            root = (sSector *)(c = new(__FILE__, __LINE__) sSector(world, 0, (sRuntimeInstance **)objectList));
            c->ID[0] = worldID[0]; c->ID[1] = worldID[1];
            ResetLightSlots(&LightTable);
            break;
        case 1:                                         // end
            merging -= merging > 0;
            sRuntimeInstance::SolveLateBindings(false);
            CreateClones(*objectList);
            fromFile = false;
            return 0;
        case 2:                                         // the runtime classes known here
            k = 0;
            for (rc = sRuntimeClass::list; rc; rc = (sRuntimeClass *)rc->next) {
                k += strlen(rc->name) + 9;
                if ((d = (unsigned int *)rc->GetInfo()) != 0)
                    k += *d;
            }
            EngFree(data);
            p = data = new(__FILE__, __LINE__) char[k];
            for (rc = sRuntimeClass::list; rc; rc = (sRuntimeClass *)rc->next) {
                ((unsigned short *)p)[0] = rc->version;
                ((unsigned short *)p)[1] = rc->category;
                strcpy(p + 4, rc->name);
                p += strlen(rc->name) + 5;
                if ((d = (unsigned int *)rc->GetInfo()) == 0) {
                    *(int *)p = 0;
                    p += 4;
                } else {
                    memcpy(p, d, *d + 4);
                    p += *d + 4;
                }
            }
            return k;
        case 3:                                         // the file version
            EngFree(data);
            data = new(__FILE__, __LINE__) char[4];
            *(int *)data = fileVersion;
            return 4;
        }
        break;
    case 1:                                             // geometry
        if (sub == 0x65 && !(*geometryList)->FindBypID((unsigned int *)data, 0)) {
            (new(__FILE__, __LINE__) sGeometry((sRuntimeInstance **)geometryList))->Load(data, dataSize);
            return 0;
        }
        break;
    case 4:                                             // object, light (2), sector (3)
        if ((*objectList)->FindBypID((unsigned int *)data, 0))
            break;
        d = (unsigned int *)(data + 8);                 // parent ID, geometry ID, flags, transform, materials
        if (!d[0] && !d[1]) {
            if (sub == 3) parent = world; else parent = root;
        } else
            parent = (sObject *)(*objectList)->FindBypID(d, 0);
        if ((g = (sRefTarget *)(*geometryList)->FindBypID(d + 2, 0)) != 0 && g->refcount)
            (g = (sRefTarget *)g->Clone())->Link((sAutoList **)&sGeometry::globallist);
        d = (unsigned int *)((char *)d + 2);            // [10]: number of materials, [11..]: their IDs
        STAB_RETV(d[10] && ((char *)(d + 11) > data + size || d[10] > (unsigned int)(data + size - (char *)(d + 11)) / 8), 0) if (!d[10]) {     // KRN-05: the material IDs (replaced by pointers in place) must lie in the chunk
            d[10] = 1; ((sMaterial **)(d + 11))[0] = &stdmat;     // (X3: the pointers start at d + 11 on x64 too; x64 writes pointer k over ID k)
        } else for (k = 0; k < (int)d[10]; k++) {
            if (!d[11 + k * 2] && !d[12 + k * 2])
                ((sRuntimeInstance **)(d + 11))[k] = 0;
            else
                ((sRuntimeInstance **)(d + 11))[k] = (*materialList)->FindBypID(d + 11 + k * 2, 0);
            if (!((sRuntimeInstance **)(d + 11))[k])
                ((sRuntimeInstance **)(d + 11))[k] = &stdmat;
        }
        d += 11 + d[10] * 2;                            // past the materials
        d += *d + 1;                                    // and the vertex colours
        switch (sub) {
        case 100: o = new(__FILE__, __LINE__) sObject(parent, (sGeometry *)g, (sRuntimeInstance **)objectList); break;
        case 3:                                         // flag (0: a box), min / max, the sectors it sees
            if (*(char *)d) return 0;
            o = new(__FILE__, __LINE__) sSectorAlignedBox(parent, (sGeometry *)g, (sRuntimeInstance **)objectList);
            d = (unsigned int *)((char *)d + 1);
            ((sSectorAlignedBox *)o)->box[0][0] = ((float *)d)[0]; ((sSectorAlignedBox *)o)->box[0][1] = ((float *)d)[1]; ((sSectorAlignedBox *)o)->box[0][2] = ((float *)d)[2];
            ((sSectorAlignedBox *)o)->box[1][0] = ((float *)d)[3]; ((sSectorAlignedBox *)o)->box[1][1] = ((float *)d)[4]; ((sSectorAlignedBox *)o)->box[1][2] = ((float *)d)[5];
            d += 7;
            // the sectors it sees (when the chunk lists them), itself and the world
            if ((char *)d < data + size)
                for (k = 0; STAB_SEL(k < (int)d[-1] && (char *)(d + k * 2 + 2) <= data + size, k < (int)d[-1]); k++)     // KRN-05: only the sector IDs in the chunk
                    ((sSector *)o)->AddVisibleSectorID(d + k * 2, false);
            ((sSector *)o)->AddVisibleSectorID((unsigned int *)data, false);
            ((sSector *)o)->AddVisibleSectorID(worldID, false);
            break;
        case 2:
            float intensity; sLight *l;  // type, colour, intensity, then the range (spherical) and the cone (conic)
            switch (k = *d++, i = *d++, intensity = *(float *)d++, k) {
            case 0: l = new(__FILE__, __LINE__) sAmbientLight(parent, (sGeometry *)g, i, intensity, (sRuntimeInstance **)objectList); break;
            case 1: l = new(__FILE__, __LINE__) sParallelLight(parent, (sGeometry *)g, i, intensity, (sRuntimeInstance **)objectList); break;
            case 2: l = new(__FILE__, __LINE__) sSphericalLight(parent, (sGeometry *)g, i, intensity, *(float *)&d[0], (sRuntimeInstance **)objectList); break;
            case 3: l = new(__FILE__, __LINE__) sConicLight(parent, (sGeometry *)g, i, intensity, *(float *)&d[0], *(float *)&d[1], (sRuntimeInstance **)objectList); break;
            default: return 0;
            }
            o = l; sCamera::dLightState++;
            break;
        default: return 0;
        }
        o->Load(data, dataSize);
        if (parent)
            ComposeTransform(((sObject *)o)->world, ((sObject *)o)->local, ((sObject *)o)->parent->world);
        else
            o->Bind((unsigned int *)data + 2, (sRuntimeInstance **)&((sObject *)o)->parent, (sRuntimeInstance **)objectList,
                    false, AssignBinding, (intptr_t)o);
        if (!g && (((unsigned int *)data)[5] | ((unsigned int *)data)[4]))
            o->Bind((unsigned int *)data + 4, (sRuntimeInstance **)&((sObject *)o)->geometry, (sRuntimeInstance **)geometryList,
                    false, CloneGeometry, 0);
        return 0;
    case 12:                                            // visible sectors of a sector
        if (!(o = (*objectList)->FindByID(((unsigned int *)data)[0], ((unsigned int *)data)[1], 0)))
            break;
        for (k = 0; k < sub; k++)
            ((sSector *)o)->AddVisibleSectorID((unsigned int *)data + 2 + k * 2, false);
        return 0;
    case 2:                                             // material
        d = (unsigned int *)data;
        pendingTex = 0;
        if ((*materialList)->FindBypID(d, 0))
            break;
        ColorToVector(d[4] << 8, col, true);
        sub = d[2];
        if (col[2] < 0.05f)
            col[2] = 0;
        if (d[6]) {
            d[2] |= 0xffffff00;
            // the file time, rounded up to an even number of seconds as FAT stores it
            d[7] = (d[7] + 1) & ~1;
            tex[1] = d[5]; tex[0] = d[7];
            if ((t = CreateTexture(data + 0x24, tex[0], tex[1])) != 0)
                m = new(__FILE__, __LINE__) sMaterial(d[2], d[3], col[2], col[1], col[0], d[5], t, (sRuntimeInstance **)materialList);
            else {
                tex[3] = 0; tex[2] = 0;
                m = new(__FILE__, __LINE__) sMaterial(d[2], d[3], col[2], col[1], col[0], d[5], 0, (sRuntimeInstance **)materialList);
                pendingTex = &m->textures[0];
            }
        } else
            m = new(__FILE__, __LINE__) sMaterial(d[2], d[3], col[2], col[1], col[0], d[5], 0, (sRuntimeInstance **)materialList);
        ((sMaterial *)m)->selfColor = sub;
        m->ID[0] = d[0]; m->ID[1] = d[1];
        *d = pendingTex != 0;
        return 4;
    case 13:                                            // texture layer of a material
        pendingTex = 0;
        if (sub < sTextureManager::NumTMU - 1) {
            // ID, material ID, layer type ("selfillu"), format [7], file time [9], name (+0x2c)
            d = (unsigned int *)data;
            d[9] = (d[9] + 1) & ~1;
            tex[1] = d[7]; tex[0] = d[9];
            t = CreateTexture(data + 0x2c, tex[0], tex[1]);
            m = (sMaterial *)sMaterial::globallist->FindBypID(d + 2, 0);
            if (m && !strncmp((char *)(d + 4), "selfillu", 8))
                m->SetTexEnvFunction(sub + 1, (RGBAFunc)0, (RGBASource)0, (RGBASource)3, (RGBASource)1, (RGBAOp)2, (RGBAOp)2,
                    (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
            if (!t) {
                tex[2] = d[0]; tex[3] = d[1];
                pendingTex = m && !m->textures[sub + 1] ? &m->textures[sub + 1] : &NullTextureSlot;
            } else if (m && !m->textures[sub + 1]) {
                m->textures[sub + 1] = t;
                t->refcount++;
                // the texture of its own takes the layer chunk's ID
                memcpy(t->ID, data, sizeof(t->ID));
            }
        }
        *d = pendingTex != 0;
        return 4;
    case 3:                                             // texture data
        if (!pendingTex)
            break;
        if (!fromFile) {
            FILE *f = fopen(path, "wb");
            if (!f) {
                _mkdir("tex");
                if (!(f = fopen(path, "wb")) && WriteMessage) {
                    WriteMessage("File write error\n");
                    return 0;
                }
            } STAB_RETV(!f, 0)     // KRN-04: no fwrite to NULL without a WriteMessage callback
            fwrite(data, 1, dataSize, f);
            fclose(f);
            struct _stat st;
            _stat(path, &st);
            struct _utimbuf ut;
            ut.actime = st.st_atime;
            ut.modtime = tex[0];
            _utime(path, &ut);
        }
        // the texture for the slot waiting for it (format of the material / layer chunk: low
        // byte MatFlag, then TexFormat); none when the device cannot take the compressed format
        *pendingTex = NewTexture(path, data, (MatFlag)(tex[1] & 0xff),
                                 (TexFormat)(tex[1] >> 8));
        STAB_DO(if (!*pendingTex) { pendingTex = 0; break; }) if (!pendingTex)     // KRN-02: NewTexture returned 0 (depth format refused)
            break;
        (*pendingTex)->refcount++;
        // it takes the ID of the chunk that asked for it
        memcpy((*pendingTex)->ID, &tex[2], 8);
        pendingTex = 0;
        return 0;
    case 8:                                             // name of an instance
        if ((o = (*objectList)->FindByID(((unsigned int *)data)[0], ((unsigned int *)data)[1], 0)) != 0
            || (o = (*materialList)->FindBypID((unsigned int *)data, 0)) != 0
            || (o = sRuntimeInstance::globallist->FindBypID((unsigned int *)data, 1)) != 0) {
            if (((sRefTarget *)o)->name)
                break;
            ((sRefTarget *)o)->name = new(__FILE__, __LINE__) char[strlen(data + 8) + 1];
            strcpy(((sRefTarget *)o)->name, data + 8);
            return 0;
        }
        break;
    case 11:                                            // clone request
        clones = new(__FILE__, __LINE__) sCloneRequest(&clones, sub);
        memcpy(clones->ID, data, sizeof(clones->ID));
        ((sCloneRequest *)clones)->d = *(sCloneRequest::Data *)(data + 8);
        return 0;
    case 10: {                                          // controller
        id = (unsigned int *)data + 2;                  // ID of the owner (the controller's own is id[-2..-1])
        sRuntimeInstance *proto, **list;
        if (((sControllerChunk *)data)->clone) proto = GlobalFind(id - 2);
        else proto = 0;
        owner = 0;
        if (id[0] && id[1])
            owner = sRuntimeInstance::globallist->FindBypID(id, 0);
        else if (!proto) {                              // a free controller
            if (sRuntimeInstance::globallist->FindBypID((unsigned int *)data, 0))
                break;
            switch (sub) {
            case 0: c = new(__FILE__, __LINE__) sFloatController(&sRuntimeInstance::globallist); break;
            case 1: c = new(__FILE__, __LINE__) sVectorController(&sRuntimeInstance::globallist); break;
            case 2: c = new(__FILE__, __LINE__) sQuatController(&sRuntimeInstance::globallist); break;
            case 3: c = new(__FILE__, __LINE__) sRGBAController(&sRuntimeInstance::globallist); break;
            case 4: c = new(__FILE__, __LINE__) sTransform3DController(&sRuntimeInstance::globallist); break;
            case 5:
            case 6: c = new(__FILE__, __LINE__) sFloatArrayController(&sRuntimeInstance::globallist); break;
            case 7: c = new(__FILE__, __LINE__) sByteController(&sRuntimeInstance::globallist); break;
            default: c = sRuntimeClass::Create(((sControllerChunk *)data)->className, &sRuntimeInstance::globallist, (uintptr_t)world, 0);
            }
            if (c)
                memcpy(c->ID, data, sizeof(c->ID));
            return 0;
        }
        n = sub;
        if ((unsigned int)n > 7) {
            if (!(rc = sRuntimeClass::GetRuntimeClass(((sControllerChunk *)data)->className)))
                break;
            n = rc->category;
        }
        switch (n) {
        case 0:
            if (owner) o = owner; else if (!(o = (*objectList)->FindBypID(id, 0)))
                return 0;
            list = (sRuntimeInstance **)&((sRefTarget *)o)->controllers;
            if ((*list)->FindBypID(id - 2, 0))
                return 0;
            if (proto)
                (c = proto->Clone())->Link((sAutoList **)list);
            else
                c = new(__FILE__, __LINE__) sFloatController(list);
            if (o->IsKindOf(0xb))
                ((sController *)c)->Assign(&((sLight *)o)->intensity, &((sLight *)o)->dirty, 0);
            goto done;
        case 1:
            if (!(o = GlobalFind(id)))
                return 0;
            list = (sRuntimeInstance **)&((sRefTarget *)o)->controllers;
            if ((*list)->FindBypID(id - 2, 0))
                return 0;
            if (proto)
                (c = proto->Clone())->Link((sAutoList **)list);
            else
                c = new(__FILE__, __LINE__) sVectorController(list);
            if (o->IsKindOf(0x17))
                ((sController *)c)->Assign(((sTransform3DController *)o)->tr.t, &((sTransform3DController *)o)->tr.flag, 0);
            goto done;
        case 2:
            if (!(o = GlobalFind(id)))
                return 0;
            list = (sRuntimeInstance **)&((sRefTarget *)o)->controllers;
            if ((*list)->FindBypID(id - 2, 0))
                return 0;
            if (proto)
                (c = proto->Clone())->Link((sAutoList **)list);
            else
                c = new(__FILE__, __LINE__) sQuatController(list);
            if (o->IsKindOf(0x17))
                ((sController *)c)->Assign(&((sTransform3DController *)o)->tr, &((sTransform3DController *)o)->tr.flag, 0);
            goto done;
        case 3:
            if (owner) o = owner; else if (!(o = (*objectList)->FindBypID(id, 0)))
                return 0;
            list = (sRuntimeInstance **)&((sRefTarget *)o)->controllers;
            if ((*list)->FindBypID(id - 2, 0))
                return 0;
            if (proto)
                (c = proto->Clone())->Link((sAutoList **)list);
            else
                c = new(__FILE__, __LINE__) sRGBAController(list);
            if (o->IsKindOf(0xb))
                ((sController *)c)->Assign(((sLight *)o)->color, &((sLight *)o)->dirty, 0);
            goto done;
        case 4:
            if (owner) o = owner; else if (!(o = (*objectList)->FindBypID(id, 0)))
                return 0;
            list = (sRuntimeInstance **)&((sRefTarget *)o)->controllers;
            if ((*list)->FindBypID(id - 2, 0))
                return 0;
            if (proto)
                (c = proto->Clone())->Link((sAutoList **)list);
            else
                c = new(__FILE__, __LINE__) sTransform3DController(list);
            if (o->IsKindOf(8))
                ((sController *)c)->Assign(&((sObject *)o)->local, &((sObject *)o)->local.flag, 0);
            goto done;
        case 5:
            if (owner) o = owner; else if (!(o = (*geometryList)->FindBypID(id, 0)))
                return 0;
            list = (sRuntimeInstance **)&((sRefTarget *)o)->controllers;
            if ((*list)->FindBypID(id - 2, 0))
                return 0;
            if (proto)
                (c = proto->Clone())->Link((sAutoList **)list);
            else
                c = new(__FILE__, __LINE__) sFloatArrayController(list);
            if (o->IsKindOf(7))
                ((sController *)c)->Assign(((sGeometry *)o)->vertices, (bool *)&((sGeometry *)o)->verticesChanged, 0);
            goto done;
        case 6:
            if (owner) o = owner; else if (!(o = (*geometryList)->FindBypID(id, 0)))
                return 0;
            list = (sRuntimeInstance **)&((sRefTarget *)o)->controllers;
            if ((*list)->FindBypID(id - 2, 0))
                return 0;
            if (proto)
                (c = proto->Clone())->Link((sAutoList **)list);
            else
                c = new(__FILE__, __LINE__) sFloatArrayController(list);
            if (o->IsKindOf(7))
                ((sController *)c)->Assign(((sGeometry *)o)->texCoords, 0, 0);
            goto done;
        case 7:
            if (owner) o = owner; else if (!(o = (*objectList)->FindBypID(id, 0)))
                return 0;
            list = (sRuntimeInstance **)&((sRefTarget *)o)->controllers;
            if ((*list)->FindBypID(id - 2, 0))
                return 0;
            if (proto)
                (c = proto->Clone())->Link((sAutoList **)list);
            else
                c = new(__FILE__, __LINE__) sByteController(list);
            if (o->IsKindOf(8))
                ((sController *)c)->Assign(&((sObject *)o)->visible, 0, 0);
        done:
            if (!c)
                break;
            if (!proto)
                memcpy(c->ID, data, sizeof(c->ID));
            ((sRefTarget *)c)->refcount++;
            if (c->IsKindOf(0x12)) {
                ((sController *)c)->self = (sController *)c;
                return 0;
            }
            ((sController *)c)->Reset();
            return 0;
        case 1000: o = sObject::globallist->FindBypID(id, 0); goto any;
        case 1012: o = GlobalFind(id); goto any;
        case 1003: o = sGeometry::globallist->FindBypID(id, 0); goto any;
        case 1004: o = sMaterial::globallist->FindBypID(id, 0); goto any;
        case 1005:
            if (!(o = sObject::globallist->FindBypID(id, 0)) || !o->IsKindOf(0xb))
                return 0;
            goto any;
        case 1006:
            if (!(o = sObject::globallist->FindBypID(id, 0)) || !o->IsKindOf(0xc))
                return 0;
        any:                                            // a controller of any instance
            if (!o) {
                if (!owner || !owner->IsKindOf(5))
                    return 0;
                o = owner;
            }
            list = (sRuntimeInstance **)&((sRefTarget *)o)->controllers;
            if ((*list)->FindBypID(id - 2, 0))
                return 0;
            if (proto)
                (c = proto->Clone())->Link((sAutoList **)list);
            else
                c = sRuntimeClass::Create(((sControllerChunk *)data)->className, list, (uintptr_t)world, 0);
            if (!c)
                return 0;
            if (!owner)
                ((sController *)c)->Assign(o, 0, 0);
            goto done;
        case 1001:                                      // render controller
            if (owner) o = owner; else if (!(o = (*objectList)->FindBypID(id, 0)))
                return 0;
            list = (sRuntimeInstance **)&((sObject *)o)->renderControllers;
            if ((*list)->FindBypID(id - 2, 0))
                return 0;
            if (proto)
                (c = proto->Clone())->Link((sAutoList **)list);
            else
                c = sRuntimeClass::Create(((sControllerChunk *)data)->className, list, (uintptr_t)world, 0);
            if (!c)
                return 0;
            if (o->IsKindOf(8))
                ((sController *)c)->Assign(o, 0, 0);
            goto done;
        case 1002: case 1007: case 1008: case 1009: case 1010: case 1011:   // sub-objects
            if (owner) o = owner; else if (!(o = GlobalFind(id)))
                return 0;
            list = &((sRefTarget *)o)->subObjects;
            if ((*list)->FindBypID(id - 2, 0))
                return 0;
            if (proto)
                (c = proto->Clone())->Link((sAutoList **)list);
            else
                c = sRuntimeClass::Create(((sControllerChunk *)data)->className, list, (uintptr_t)world, 0);
            STAB_RETV(!c, 0) memcpy(c->ID, data, sizeof(c->ID));     // KRN-06: CreateInstance failed
            return 0;
        }
        break;
    }
    case 6:                                             // instance data in / out
    case 7:
        d = (unsigned int *)data;
        if ((d[2] || d[3]) && (o = GlobalFind(d + 2)) != 0)
            o = o->FindSubObjectByID(d[0], d[1], 1);
        else
            o = GlobalFind(d);
        if (!o)
            return 0;
        if (cmd == 6) {
            o->Load(data + 0x10, size - 0x10);
            if (!o->IsKindOf(0x12) || !((sController *)o)->target)
                return 0;
            ((sController *)o)->Reset();
            return 0;
        }
        EngFree(data);
        data = o->GetData(0, &k);
        return data ? k : 0;
    }
    return 0;
}

// FUNCTION: KERNEL 0x100093d0
void cEngAnswer::CreateClones(sObject *top)
{
    sRuntimeInstance **pp = &clones;
    sCloneRequest *c;
    while ((c = (sCloneRequest *)*pp) != 0) {
        if ((*objectList)->FindBypID(c->ID, 0)) {
            delete c;
            continue;
        }
        sObject *parent = (sObject *)(*objectList)->FindBypID(c->d.parent, 0);
        if (!parent)
            parent = root;
        sObject *src = (sObject *)top->FindBypID(c->d.source, 0);
        if (src) {
            sObject *o = (sObject *)src->Clone();
            if (c->flags & 1)
                o->RecCloneSubHierarchy(src);
            o->ID[0] = c->ID[0];
            o->ID[1] = c->ID[1];
            o->ChangeParent(parent, true);
            VectorCopy(o->local.t, c->d.pos);
            float *m = o->local.m[0];
            int i, j;
            for (i = 0; i < 3; i++)
                for (j = 0; j < 3; j++, m++)
                    *m = i == j ? 1.0f : 0.0f;
            for (i = 0; i < 3; i++)
                o->local.Rotate(i, c->d.rot[i], 0);
            o->Link((sAutoList **)objectList);
            o->local.flag = true;
            delete c;
        } else
            pp = (sRuntimeInstance **)&c->next;
    }
}

// sObject chunk: ID, parent ID, geometry ID, flags, position, rotation, the materials (Answer
// replaced their IDs by pointers), the vertex colours.
// FUNCTION: KERNEL 0x10009600
int sObject::Load(char *data, int size)
{
    int i, n;
    ID[0] = ((unsigned int *)data)[0];
    ID[1] = ((unsigned int *)data)[1];
    renderFlags = data[0x18] & 2;
    visible = data[0x19] != 0;
    data += 0x1a;
    VectorCopy(local.t, *(float (*)[3])data);
    data += 0xc;
    InitTransform(local, true, false);
    for (i = 0; i < 3; i++, data += 4)
        local.Rotate(i, *(float *)data, 0);
    if (geometry && geometry->numFaces) {
        sMaterial **old = geometry->materials;
        int nold = geometry->numMaterials;
        geometry->numMaterials = *(int *)data;
        data += 4;
        n = geometry->faceFlags[geometry->numFaces - 1] + 1;
        geometry->materials = new(__FILE__, __LINE__) sMaterial *[n];
        if (geometry->numMaterials > n)
            geometry->numMaterials = n;
        for (i = 0; i < geometry->numMaterials; i++)
            geometry->materials[i] = ((sMaterial **)data)[i];
        copyoverlap(geometry->materials + geometry->numMaterials, geometry->materials, (n - geometry->numMaterials) * (int)sizeof(sMaterial *));
        geometry->numMaterials = n;
        for (i = 0; i < geometry->numMaterials; i++)
            geometry->materials[i]->refcount++;
        if (old) {
            for (i = 0; i < nold; i++)
                old[i]->DeleteMe();
            delete[] old;
        }
        unsigned int *c = (unsigned int *)data + ((int *)data)[-1] * 2;
        n = *c;
        n = n < geometry->numVertices ? n : geometry->numVertices;
        if (n && geometry->numVertices) {
            c++;
            bool fresh = !GEO_COLORS(geometry);
            if (!GEO_COLORS(geometry))
                GEO_COLORS(geometry) = new(__FILE__, __LINE__) unsigned int[geometry->numVertices];
            for (i = 0; i < STAB_SEL(n, geometry->numVertices); i++, c++)     // KRN-05: only the colours the chunk has
                GEO_COLORS(geometry)[i] = dwrev(*c) | 0xff000000;
            STAB_DO(if (fresh) for (; i < geometry->numVertices; i++) GEO_COLORS(geometry)[i] = 0xffffffff)   // A3-SIDE-13: a short list left the rest of a new array uninitialised (per-run colours): opaque white
        }
    }
    sGeometry *g = geometry;
    if (g) {
        unsigned char fl = GEO_FLAGS(g);
        if ((fl & 3) == 1 && !g->strips)
            geometry->strips = g->CreateStrips();
        else if ((fl & 2) && !g->drawList)
            g->CreateDrawList(false, !(fl & 4), true, true);
        if ((GEO_FLAGS(geometry) & 3) == 3 && geometry->drawList && !geometry->source) {
            // the draw list holds everything: drop the source arrays
            delete[] geometry->vertices;
            geometry->vertices = 0;
            delete[] geometry->normals;
            geometry->normals = 0;
            delete[] geometry->faceIndices;
            geometry->faceIndices = 0;
            delete[] geometry->faces;
            geometry->faces = 0;
            delete[] GEO_ORDER(geometry);
            GEO_ORDER(geometry) = 0;
            delete[] geometry->texCoords;
            geometry->texCoords = 0;
            delete[] geometry->tcIndex[0];
            geometry->tcIndex[0] = 0;
            delete[] geometry->tcIndex[1];
            geometry->tcIndex[1] = 0;
            delete[] geometry->strips;
            geometry->strips = 0;
            if (GEO_COLORS(geometry)) {
                delete[] GEO_COLORS(geometry);
                GEO_COLORS(geometry) = new(__FILE__, __LINE__) unsigned int;
            }
            if (geometry->specularColors) {
                delete[] geometry->specularColors;
                geometry->specularColors = 0;
            }
            sRefTarget::DeleteList((sRefTarget **)&geometry->controllers);
            geometry->numTexCoords = 0;
            geometry->numVertices = 0;
        }
    }
    return 0;
}

// sGeometry chunk: ID, flags, vertices, faces (13 bytes: 3 vertex indices, 3 texture
// coordinate indices, material), texture coordinates, then optional 'TMAP' (more texture
// coordinate index sets) and 'NORM' (normals) blocks.
// FUNCTION: KERNEL 0x10009d60
int sGeometry::Load(char *data, int size)
{
    char *p = data;
    int i, n;
    GEO_FLAGS(this) = data[8];
    ID[0] = ((unsigned int *)data)[0];
    ID[1] = ((unsigned int *)data)[1];
    numVertices = *(int *)(data + 9);
    STAB_DO(if (numVertices < 0 || numVertices > (size - 0x11) / 12) { numVertices = 0; return 0; }) data += 0xd;     // KRN-05: counts larger than the chunk
    vertices = (float (*)[3])new(__FILE__, __LINE__) char[numVertices * 12];
    memcpy(vertices, data, numVertices * 12);
    data += numVertices * 12;
    normals = (float (*)[3])new(__FILE__, __LINE__) char[numVertices * 12];
    numFaces = *(int *)data;
    STAB_DO(if (numFaces < 0 || numFaces > (size - (int)(data + 8 - p)) / 13) { numFaces = 0; return 0; }) data += 4;     // KRN-05
    faceIndices = (int (*)[3])new(__FILE__, __LINE__) char[numFaces * 12];
    faces = new(__FILE__, __LINE__) char[numFaces * 16];
    faceFlags = new(__FILE__, __LINE__) unsigned char[numFaces];
    GEO_ORDER(this) = new(__FILE__, __LINE__) unsigned short[numFaces];
    // faces sorted by material: count, then place
    int end = numFaces * 13;
    int nmat = 0;
    for (i = 12; i < end; i += 13)
        if (nmat <= (unsigned char)data[i])
            nmat = (unsigned char)data[i];
    nmat++;
    int *first = (int *)new(__FILE__, __LINE__) char[nmat * 4 + 4];
    memset(first, 0, nmat * 4 + 4);
    for (i = 12; i < end; i += 13)
        first[(unsigned char)data[i] + 1]++;
    for (i = 2; i < nmat; i++)
        first[i] += first[i - 1];
    numTexCoords = *(int *)(data + numFaces * 13);
    bool stabBadTc = false;
    STAB_DO(if (numTexCoords < 0 || numTexCoords > (size - (int)(data + numFaces * 13 + 4 - p)) / 8) { numTexCoords = 0; stabBadTc = true; })     // A2-CPK-04: a texture-coordinate count larger than the chunk: none, and no TMAP / NORM blocks (they would index the missing coordinates)
    if (numTexCoords != 0)
        tcIndex[0] = (unsigned short *)new(__FILE__, __LINE__) char[numFaces * 6];
    for (i = 0; i < numFaces; i++, data += 13) {
        unsigned short *s = (unsigned short *)data;
        unsigned int k = GEO_ORDER(this)[i] = (unsigned short)first[(unsigned char)data[12]];
        first[(unsigned char)data[12]]++;
        faceIndices[k][0] = STAB_SEL(s[0] < numVertices ? s[0] : 0, s[0]);     // KRN-05: a vertex index past the vertices becomes 0
        faceIndices[k][1] = STAB_SEL(s[1] < numVertices ? s[1] : 0, s[1]);
        faceIndices[k][2] = STAB_SEL(s[2] < numVertices ? s[2] : 0, s[2]);
        if (tcIndex[0])
            *(sTri16 *)&tcIndex[0][k * 3] = *(sTri16 *)(s + 3);
        faceFlags[k] = data[12];
    }
    delete[] first;
    data += 4;
    if (numTexCoords) {
        texCoords = new(__FILE__, __LINE__) char[numTexCoords * 8];
        memcpy(texCoords, data, numTexCoords * 8);
        data += numTexCoords * 8;
    }
    GEO_FLAGS(this) >>= 1;
    n = data - p;
    while (n != size) {
        STAB_DO(if (stabBadTc || size - n < 4) break)     // A2-CPK-04: no block tag past the chunk
        if (*(int *)data == 'PAMT') {                      // "TMAP"
            STAB_DO(if (size - n < 5) break)     // A2-CPK-04: the set count past the chunk
            int sets = data[4];
            n += 5;
            data += 5;
            for (; sets > 0; sets--) {
                STAB_DO(if (n + 1 + numFaces * 6 > size) { n = size; break; }) n += 1 + numFaces * 6;     // K-TMAP: a set past the chunk ends the extra blocks
                int k = *data++ - 1;
                if (STAB_SEL(k >= 0 && k < 4, k < 4)) {     // K-TMAP: set byte 0 or >= 0x80 indexed before tcIndex
                    if (!tcIndex[k])
                        tcIndex[k] = (unsigned short *)new(__FILE__, __LINE__) char[numFaces * 6];
                    for (i = 0; i < numFaces; i++, data += 6)
                        *(sTri16 *)&tcIndex[k][GEO_ORDER(this)[i] * 3] = *(sTri16 *)data;
                } else
                    data += numFaces * 6;
            }
        } else if (*(int *)data == 'MRON') {               // "NORM"
            int len = numVertices * 12;
            STAB_DO(if (n + 4 + len > size) { n = size; break; }) n += 4 + len;     // KRN-05: a NORM block past the chunk
            memcpy(normals, data + 4, len);
            data += 4 + len;
            sharedFlags |= 4;
        } else
            break;
    }
    ComputeNormals(true, !(sharedFlags & 4), true);
    ComputeBoundingBox();
    return n;
}

// FUNCTION: KERNEL 0x10007060 cServer::AccesResponseData
// FUNCTION: KERNEL 0x10007070 cServer::operator=
// FUNCTION: KERNEL 0x100070a0 cAnswer::cAnswer(const cAnswer &)
// FUNCTION: KERNEL 0x100070f0 cAnswer::operator=
// FUNCTION: KERNEL 0x10007150 cAnswer::`vector deleting destructor'
// FUNCTION: KERNEL 0x100071c0 cEngAnswer::sCloneRequest::sCloneRequest
// FUNCTION: KERNEL 0x100071e0 cEngAnswer::~cEngAnswer
// FUNCTION: KERNEL 0x100071f0 cEngAnswer::cEngAnswer(const cEngAnswer &)
// FUNCTION: KERNEL 0x100072f0 cEngAnswer::operator=
// FUNCTION: KERNEL 0x100073d0 cEngAnswer::`vector deleting destructor'
// FUNCTION: KERNEL 0x10007440 sBind::`vector deleting destructor' (= sCloneRequest by ICF)
