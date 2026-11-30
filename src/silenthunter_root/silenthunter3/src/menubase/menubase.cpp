#define MENUBASE_CPP    // menubase.h: this file defines MenuMoveController, ~MenuTexName and ReleaseMat itself
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "menuruntime.h"
#include "../SH3/input.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_UI_APPLY(cam)
#define MOD_FOCUS_CURSOR(x, y)              ((CGameInput*)sInput::Input)->SetCursorClientPos(x, 0x300 - y)
#define MOD_UI_TEXFLAGS(f)                  f
#endif
#line 8
// menubase.cpp -- MenuItem and its bitmap/text mix-ins (sh3.exe 0x4caf10-0x4ccd10).  The definition order is
// sh3.exe's emission order read back through cl's end phase (TU_MAP.md "Function order").
#include "../Stability/Stability.h"
// Small helpers.  cl compiles a function template instance at the end of the TU, so a function that uses
// one is compiled behind the others, in the end phase.
template <class T> inline void SafeDelete(T* p) { if (p) delete p; }
template <class T> inline void ClampMin(T& a, T b) { if (a < b) a = b; }

bool g_MenuInputFree = true;     // 0x53d220  cleared while a disabled parent is updated
float g_MenuEaseKeys[5] = { 0.0f, 0.15f, 0.5f, 0.85f, 1.0f };   // 0x53d224

// Smooth 1 -> 0 ease curve used by the move animation (Bezier through g_MenuEaseKeys).
// FUNCTION: SH3 0x004cc270
static float Ease(float t)
{
    float pos = t * 4.0f;
    float r = pos + 0.499f;                         // round to the nearest key
    r += 8388608.0f;
    int k = *(unsigned char*)&r - 1;
    ClampMin(k, 0); STAB_RETV(k > 3, 0.0f)   // UI-07: k 0..3 stay in the 5-key table; a long overshoot gives k 4..254; 0 = the end of the move
    float tan;
    float in = GetDefBezierTangents(g_MenuEaseKeys, 5, 1, k, &tan);
    Quat c;
    GetBezierCoefs(c, g_MenuEaseKeys[k], g_MenuEaseKeys[k + 1], tan, in);
    float u[3];                                     // u, u^2, u^3: one frame object, only u[1] is spilled
    u[0] = pos - (float)k;
    u[1] = u[0] * u[0]; u[2] = u[0] * u[0] * u[0];
    return c.z * u[2] + c.y * u[1] + c.x * u[0] + c.w;
}

// MenuMaterials: one item's list of bitmaps.  Entry i is a Kernel material (refcounted, shared
// between clones) with an optional TGA texture, plus its texture rectangle (u0, v0, u1, v1;
// default 0, 0, 1, 1).  SetBitmap grows the list on demand.  Loaded textures get a MenuTexName
// tag with their file name so that RestoreMenuTexture can reload them after a device reset.
// m_frame selects the bitmap an item currently draws (used by multi-frame controls).
// (The blank and comment lines in this file are line-number padding: the EngAlloc calls
// below pass their __LINE__ to the engine allocator, as in the original object.)
// FUNCTION: SH3 0x004cafb0
MenuMaterials::MenuMaterials(const MenuMaterials& src)
{
    m_count = src.m_count;
    m_frame = src.m_frame; m_mats = 0;
    m_mats = new(__FILE__, __LINE__) MenuMaterial*[m_count]; // @line 50
    for (int i = 0; i < m_count; i++) {
        if (src.m_mats[i])
            m_mats[i] = new(__FILE__, __LINE__) sMaterial(*src.m_mats[i]); // @line 53
        if (m_mats[i]) m_mats[i]->refcount++;
    }
    m_uv = new(__FILE__, __LINE__) float[m_count][4]; // @line 56
    memcpy(m_uv, src.m_uv, m_count * sizeof(m_uv[0]));
}

// ------------------------------------------------------------------ MenuItem overview
// Every menu element (pages, groups, buttons, texts, ...; the subclasses are in
// menucontrols.cpp) is a MenuItem in a tree: the constructor links the item at the head of
// its parent's child list, the destructor deletes the children.
//
// Position: m_x/m_y are relative to the parent (GetAbsPos adds the parents' offsets); the
// point is the item's top-left corner in window coordinates with y pointing up (DrawFrame
// draws from y down to y - h).  SetFocus converts to client coordinates as 768 - y, so the
// menu space is presumably 768 units high.
//
// Show(show, time): fades m_alpha to 1 or 0 over `time` seconds (time <= 0: at once) and
// starts the item's show/hide key animation (m_anim[0] / m_anim[1], SetAnimation; with a
// delay they are started by a MenuTimerController).  MoveTo(x, y, w, h, time): an eased move
// (Ease: a Bezier curve through g_MenuEaseKeys) from the current rectangle to the new one.
// Action advances both every frame and then updates the children.  While anything fades or
// moves, g_MenuInput.Lock() is called (input is held off during transitions; static texts
// excepted for moves).  A disabled item (m_state 0) clears g_MenuInputFree while its children
// are updated.
//
// The parent is informed of each transition with a MenuMessage (menubase.h): shown, hidden,
// faded in/out, animation started, move started/done, focus lost/got (p1 = the item's ID).
// Pages and controls answer them in their Message handlers.
//
// FindByID searches the subtree depth-first (with a warning box unless `quiet`).
//
//
// FUNCTION: SH3 0x004cc320
void MenuMaterials::SetBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat,
                              unsigned int color, float u0, float v0, float u1, float v1)
{
    char msg[256];
    if (i >= m_count) {
        MenuMaterial** mats = (MenuMaterial**)EngAlloc(i * 4 + 4, __FILE__, __LINE__); // @line 92
        float (*uv)[4] = (float(*)[4])EngAlloc((i + 1) * 16, __FILE__, __LINE__); // @line 93
        for (int k = 0; k <= i; k++) {
            mats[k] = k < m_count ? m_mats[k] : 0;
            if (k < m_count) {
                memcpy(uv[k], m_uv[k], sizeof(uv[k]));   // one 16-byte copy: sh3.exe reads m_uv once per row

            } else {
                uv[k][0] = 0;
                uv[k][1] = 0;
                uv[k][2] = 1.0f;
                uv[k][3] = 1.0f;
            }
        }
        if (m_mats) EngFree(m_mats);
        m_mats = mats;
        if (m_uv) EngFree(m_uv);
        m_uv = uv;
        m_count = i + 1;
    } else {
        ReleaseMat(i);

    }

    m_mats[i] = new(__FILE__, __LINE__) sMaterial(color, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0); // @line 116
    m_mats[i]->refcount++;
    if (file && *file) {
        m_mats[i]->textures[0] = LoadTgaTexture(file, MOD_UI_TEXFLAGS(texFlags), texFormat, 0);   // (modernization build: bilinear when the UI is scaled)
        sTexture* tex = m_mats[i]->textures[0];
        if (!tex) {
            sprintf(msg, "File not found: %s", file);
            WriteMessage(msg);
        } else {
            bool known = false;
            sRuntimeInstance* sub = tex->subObjects;
            if (sub) {
                do {
                    if (sub->IsKindOf(0x0aeae487))
                        known = true;
                    sub = (sRuntimeInstance*)sub->next;
                } while (sub);
                if (known)
                    goto done;
            }

            new(__FILE__, __LINE__) MenuTexName(&m_mats[i]->textures[0]->subObjects, file); // @line 137
        }
    }
done: if (m_mats[i]->textures[0]) m_mats[i]->textures[0]->refcount++;
    m_uv[i][0] = u0; m_uv[i][1] = v0; m_uv[i][2] = u1; m_uv[i][3] = v1;
}

// FUNCTION: SH3 0x004cb090
void MenuMaterials::SetUV(int i, float u0, float v0, float u1, float v1)
{
    m_uv[i][0] = u0; m_uv[i][1] = v0; m_uv[i][2] = u1; m_uv[i][3] = v1;
}

// FUNCTION: SH3 0x004cb0d0
void MenuMaterials::Alloc(int n)
{
    if (m_count <= n) {
        m_count = n;
        m_mats = new(__FILE__, __LINE__) MenuMaterial*[n]; // @line 155
        m_uv = new(__FILE__, __LINE__) float[m_count][4]; // @line 156
        for (int i = 0; i < m_count; i++) {
            m_mats[i] = 0;
            m_uv[i][0] = 0;
            m_uv[i][1] = 0;
            m_uv[i][2] = 1.0f;
            m_uv[i][3] = 1.0f;
        }
    }
}

// The previous Tex.restore callback, chained by RestoreMenuTexture.
// (the previous Tex.restoreCallback: g_MenuPrevTexRestore_g1, menumanagers.cpp)

// Reloads a menu texture from its file when the device lost its surfaces.
// FUNCTION: SH3 0x004cb160
static void RestoreMenuTexture(sTexture* tex, int arg)
{
    if (g_MenuPrevTexRestore_g1)
        g_MenuPrevTexRestore_g1(tex, arg);
    if (!tex || tex->renderTarget)
        return;
    for (sRuntimeInstance* sub = tex->subObjects; sub; sub = (sRuntimeInstance*)sub->next) {
        if (sub->IsKindOf(0x0aeae487)) {
            char* data = ReadBinaryFile(((MenuTexName*)sub)->fileName, 0);
            if (data) {
                tex->SetData(data, (DataFormat)2);
                tex->Update(0, 0, 0, 0, 0, 0, 0, 0, 0);
                FileMemFree(data);
            }
            return;
        }
    }
}

// FUNCTION: SH3 0x004cb200
void MenuMaterials::ReleaseTextures()
{
    if (Tex.restoreCallback != RestoreMenuTexture) {
        g_MenuPrevTexRestore_g1 = Tex.restoreCallback;
        Tex.restoreCallback = RestoreMenuTexture;
    }
    for (int i = 0; i < m_count; i++) {
        MenuMaterial* mat = m_mats[i];
        if (mat && mat->textures[0] && mat->textures[0]->renderTarget
            && mat->textures[0]->dataSize > 0x400)
            mat->textures[0]->Release();
    }
}

// FUNCTION: SH3 0x004cb260
void MenuText::SetText(char* text)
{
    m_text = text;
    m_textID = -1;
}

// FUNCTION: SH3 0x004cb280
void MenuText::SetTextID(int id)
{
    char* text = id != -1 ? g_MenuStrings.GetString(id) : 0;
    m_textID = id;
    m_text = text;
}

// FUNCTION: SH3 0x004cb2b0
void MenuText::SetTextEx(char* text, MenuFont* font, int format)
{
    SetText(text);
    m_font = font;
    m_format = format;
}

// FUNCTION: SH3 0x004cb2e0
void MenuText::SetTextIDEx(int id, MenuFont* font, int format)
{
    SetTextID(id);
    m_font = font;
    m_format = format;
}

// FUNCTION: SH3 0x004cb310
void MenuText::RemapText(char** oldStrings)
{
    for (int i = 0; i < g_MenuStrings.m_count; i++) {
        if (m_text == oldStrings[i]) {
            m_text = g_MenuStrings.m_strings[i];
            return;
        }
    }
}

// (g_MenuShowFrames_z0, the debug frames switch, is defined in menumanagers.cpp)
// FUNCTION: SH3 0x004cc5d0
void MenuMaterials::Free()
{
    for (int i = 0; i < m_count; i++)
        ReleaseMat(i);
    EngFree(m_mats);
    m_mats = 0;
    EngFree(m_uv);
    m_uv = 0;
    m_count = 0;
}






inline void ClearVec3(float* v) { v[2] = 0; v[1] = 0; v[0] = 0; }   // FITTED
// FUNCTION: SH3 0x004cc920 -- tint loop, m_anim memset (sh3.exe's lea/xor/[edx] pair), name stored in the strcpy argument (item 49), m_from/m_to through ClearVec3 (FITTED)
MenuItem::MenuItem(MenuItem* parent, const char* name, unsigned int id)
    : sRefTarget(0)
{
    m_parent = parent;
    if (parent)
        Link((sAutoList**)&parent->m_children);
    if (name) {
        char* p = (char*)EngAlloc(strlen(name) + 1, __FILE__, __LINE__); // @line 275
        strcpy(this->name = p, name);   // FITTED (item 49): the name store after the source load, as sh3.exe
    }
    ID[0] = id;
    m_children = 0;
    ID[1] = 0xf00f6aa6;
    for (int i = 0; i < 4; i++)
        m_tint[i] = 1.0f;
    m_alpha = 0;
    m_fadeSpeed = 0;
    m_74 = 0;
    m_70 = 0;
    m_z = 0;
    m_y = 0;
    m_x = 0;
    m_h = 0;
    m_w = 0;
    m_state = 1;
    memset(m_anim, 0, sizeof(m_anim));
    ClearVec3(m_from);   // the helper's own stores end the name register's range as in sh3.exe (pop edi after them)
    ClearVec3(m_to);
    m_toH = 0;
    m_fromH = 0;
    m_toW = 0;
    m_fromW = 0;
    m_moveSpeed = 0;
    m_moveT = 0;
}
// FUNCTION: SH3 0x004cb350
void MenuItem::Draw(void* cam)
{
    if (m_alpha < 1e-05f)
        return;
    for (MenuItem* c = m_children; c; c = (MenuItem*)c->next)
        MOD_UI_APPLY(cam) c->Draw(cam);   // (modernization build: the UI mapping again after a child's 3D view)
    if (g_MenuShowFrames_z0)
        DrawFrame(cam, 0xffffff40, 0, 0);
}
// FUNCTION: SH3 0x004cb3a0
void MenuItem::Show(bool show, float time, bool recurse)
{
    if (time <= 0) {
        m_fadeSpeed = 0;
        m_alpha = (float)(unsigned char)show;
    } else {
        m_fadeSpeed = 1.0f / time;
        if (!show) {
            m_fadeSpeed = -m_fadeSpeed;
            m_parent->Message(MM_HIDDEN, ID[0], 0);
            goto hide;
        }
        m_parent->Message(MM_SHOWN, ID[0], 0);
    }
    if (show) {
        if (m_anim[0]) {
            m_anim[0]->Reset();
            m_parent->Message(MM_SHOW_ANIM, ID[0], 0);
        }
    } else {
hide:
        if (m_anim[1]) {
            m_anim[1]->Reset();
            m_parent->Message(MM_HIDE_ANIM, ID[0], 0);
        }
    }
    if (recurse)
        for (MenuItem* c = m_children; c; c = (MenuItem*)c->next)
            c->Show(show, time, true);
}
// FUNCTION: SH3 0x004cb480
void MenuItem::MoveTo(float x, float y, float w, float h, float time)
{
    if (time <= 0) {
        m_x = x; m_y = y; m_z = 0;
        m_w = w > 0 ? w : 0.0f;
        m_h = h > 0 ? h : 0.0f;   // sh3.exe: `fld h` / `fld 0.0` + fstp in both arms (the m_w form); the if/else
        return;
    }
    m_moveT = 1.0f; m_moveSpeed = 1.0f / time;
    float* p = &m_x; m_from[0] = p[0];   // FITTED: m_x..m_z read through a pointer (as SetAnimation's AddVec3):
    m_from[1] = p[1]; m_from[2] = p[2];  // the copies then stay behind the m_moveT/m_moveSpeed stores
    SetVec3(m_to, x, y, 0);   // menubase.h: m_to[1] is stored before m_to[0], m_to[2] = 0 before m_fromW's load
    m_fromW = m_w;
    m_toW = w > 0 ? w : m_w;
    m_fromH = m_h;
    m_toH = h > 0 ? h : m_h;
    m_parent->Message(MM_MOVE_STARTED, ID[0], 0);
}
// FUNCTION: SH3 0x004cb5d0
bool MenuItem::SetParent(MenuItem* parent, bool keepPos)
{
    if (!parent || m_parent == parent)
        return false;
    if (FindByID(parent->ID[0], this, true)) {
        MessageBoxA(0, "The new parent could not be an item from this hierarchy!", "Warning", MB_ICONWARNING);
        return false;
    }
    float x = m_x, y = m_y, px, py;
    if (keepPos) {
        GetAbsPos(&x, &y);
        parent->GetAbsPos(&px, &py);
        x -= px; y -= py;
    }
    sAutoList** link = (sAutoList**)&m_parent->m_children;
    while (*link) {
        if (*link == this) {
            sAutoList* n = (*link)->next;
            if (n)
                n->pprev = link;
            *link = n;
            break;
        }
        link = &(*link)->next;
    }
    m_parent = parent;
    next = parent->m_children;
    pprev = (sAutoList**)&parent->m_children;
    if (parent->m_children)
        parent->m_children->pprev = &next;
    m_parent->m_children = this;
    MoveTo(x, y, m_w, m_h, 0);
    return true;
}
// FUNCTION: SH3 0x004cb6e0
MenuItem* MenuItem::CopyTo(MenuItem* parent)
{
    if (!parent)
        return 0;
    if (m_parent != parent && FindByID(parent->ID[0], this, true)) {
        MessageBoxA(0, "Could not copy on the same hierarchy!", "Warning", MB_ICONWARNING);
        return 0;
    }
    return CloneItem(parent);
}
// FUNCTION: SH3 0x004cb730
void MenuItem::SetFocus(MenuItem* item, bool moveMouse)
{
    if (item == g_MenuFocus_p3)
        return;
    if (g_MenuFocus_p3 && g_MenuFocus_p3->m_parent)
        g_MenuFocus_p3->m_parent->Message(MM_FOCUS_LOST, g_MenuFocus_p3->ID[0], 0);
    g_MenuFocus_p3 = item;
    if (item && item->m_parent)
        item->m_parent->Message(MM_FOCUS_GOT, item->ID[0], 0);
    if (moveMouse) {
        float x, y;
        g_MenuFocus_p3->GetAbsPos(&x, &y);
        int mx = (int)(x + g_MenuFocus_p3->m_w * 0.6666667f);
        int my = (int)(y - g_MenuFocus_p3->m_h * 0.5f);
        g_MenuInput.m_mouseX = mx;
        g_MenuInput.m_mouseY = my;
        MOD_FOCUS_CURSOR(mx, my);   // SetCursorClientPos(mx, 0x300 - my) (modernization build: the layout -> client map)
    }
}
// FUNCTION: SH3 0x004cb800
void MenuItem::GetAbsPos(float* x, float* y)
{
    *x = m_x; *y = m_y;
    for (MenuItem* p = m_parent; p; p = p->m_parent) {
        *x += p->m_x; *y += p->m_y;
    }
}
// FUNCTION: SH3 0x004cb840
MenuItem* MenuItem::FindByID(unsigned int id, MenuItem* from, bool quiet)
{
    char msg[128];
    if (!from) {
        MenuItem* found = FindByID(id, this, false);
        if (!found && !quiet) {
            sprintf(msg, "Menu ID not found: 0x%08x!", id);
            MessageBoxA(0, msg, "Warning", MB_ICONWARNING);
        }
        return found;
    }
    if (from->ID[0] == id)
        return from;
    for (MenuItem* c = from->m_children; c; c = (MenuItem*)c->next) {
        MenuItem* found = FindByID(id, c, false);
        if (found)
            return found;
    }
    return 0;
}
// FUNCTION: SH3 0x004cb8f0
bool MenuItem::HitTest(float* angle, float x, float y, float radius, bool ellipse)
{
    bool hit = true;
    float px, py;
    STAB_SEL(this, g_MenuFocus_p3)->GetAbsPos(&px, &py);     // UI-32: its own position (every caller tests the focus)
    if (x < px || px + m_w < x || py < y || y + m_h < py)
        hit = false;
    float hw = m_w * 0.5f; float hh = m_h * 0.5f;
    float dx = x - (hw + px);
    float dy = y - (py - hh);
    float d2 = dx * dx; d2 += dy * dy;
    if (d2 < radius * radius)
        hit = false;
    float a = -(float)atan2(-dx, dy);
    *angle = a;
    if (ellipse) {
        float c = (float)cos(a);
        float s = (float)sin(a);
        if (c * c * hw * hw + s * s * hh * hh < d2)
            return false;
    }
    return hit;
}
// FUNCTION: SH3 0x004cc640 (the test reads g_MenuInputFree again, not the saved copy)
void MenuItem::Action(float dt)
{
    sRefTarget::Action(dt);
    if (m_fadeSpeed != 0) {
        g_MenuInput.Lock();
        m_alpha = dt * m_fadeSpeed + m_alpha;
        if (m_alpha > 1.0f) {
            m_alpha = 1.0f; m_fadeSpeed = 0;
            m_parent->Message(MM_FADED_IN, ID[0], 0);
        } else if (m_alpha < 0) {
            m_alpha = 0; m_fadeSpeed = 0;
            m_parent->Message(MM_FADED_OUT, ID[0], 0);
        }
    }
    if (m_moveT > 0) {
        if (GetClassID() != MCID_STATIC_TEXT)
            g_MenuInput.Lock();
        m_moveT -= dt * m_moveSpeed;
        if (m_moveT <= 0)
            m_parent->Message(MM_MOVE_DONE, ID[0], 0);
        float e = Ease(m_moveT);
        m_x = (m_from[0] - m_to[0]) * e + m_to[0];
        m_y = (m_from[1] - m_to[1]) * e + m_to[1];
        m_z = (m_from[2] - m_to[2]) * e + m_to[2];
        float to = m_toW; m_w = (m_fromW - to) * e + to;
        to = m_toH; m_h = (m_fromH - to) * e + to;
    }
    bool saved = g_MenuInputFree;
    if (g_MenuInputFree && m_state != 0) g_MenuInputFree = true;
    else g_MenuInputFree = false;
    for (MenuItem* c = m_children; c; c = (MenuItem*)c->next)
        c->Action(dt);
    g_MenuInputFree = saved;
}
inline void AddVec3(float* v, const float* a) { v[0] += a[0]; v[1] += a[1]; float t = v[2]; v[2] = t + a[2]; } // FITTED
// FUNCTION: SH3 0x004cc810
void MenuItem::SetAnimation(int which, sKeyController* anim, float delay)
{
    SafeDelete(m_anim[which]);

    m_anim[which] = anim;
    anim->Link((sAutoList**)&controllers);
    anim->Assign(&m_x, 0, 0);
    anim->Stop();
    for (int i = 0; i < anim->keyCount; i++) {
        AddVec3(anim->keyValues + i * 3, &m_x);   // FITTED helper (AddVec3 above): sh3.exe reads m_x/m_y/m_z
    }
    if (delay > 0) {
        MenuTimerController* t = new(__FILE__, __LINE__) MenuTimerController((sRuntimeInstance**)(sAutoList**)&controllers, delay); // @line 531
        t->Assign(anim, 0, 0);
        m_anim[which] = t;
    }
}

// FUNCTION: SH3 0x004cba10
void MenuItem::ReleaseTextures()
{
    MenuMaterials::ReleaseTextures();
    for (MenuItem* c = m_children; c; c = (MenuItem*)c->next)
        c->ReleaseTextures();
}
// FUNCTION: SH3 0x004cba40 -- `(float)dash` written at each use (one CSE temp, loaded first: sh3.exe's `fld period / fadd [p]`); function-level x/y walk the edges (FITTED)
void MenuItem::DrawFrame(void* camera, unsigned int color, int dash, int phase)
{
    sCamera* cam = (sCamera*)camera;
    float left, top, right, bottom;   // window coordinates (y up)
    if (GetClassID() == MCID_PAGE) {
        left = 5.1f;
        bottom = 6.1f;
        right = (float)cam->viewportRight - 5.1f - 1.0f;
        top = (float)cam->viewportBottom - 5.1f - 1.0f;
    } else {
        GetAbsPos(&left, &top);
        right = left + m_w - 1.0f;
        top = top - 1.0f;
        bottom = top - m_h + 1.0f;
    }
    if (dash <= 0) {
        cam->BeginLines(true);
        cam->MoveTo2D(left, top, color);
        cam->LineTo2D(right, top, 0u); cam->LineTo2D(right, bottom, 0u);
        cam->LineTo2D(left, bottom, 0u); cam->LineTo2D(left, top, 0u);
        cam->EndLines();
        return;
    }
    cam->BeginLines(false);
    cam->MoveTo2D(top, left, color);
    float off = (float)phase - (float)dash * 0.5f;
    float half = (float)dash * 0.5f;
    float start = off < 0 ? 0 : off;
    float first = off < 0 ? half + off : half; float base, x, y;
    {   y = top;  // top edge
        float s = start + left;
        cam->MoveTo2D(s, y, 0u);
        cam->LineTo2D(s + first, y, 0u);
        base = (float)dash + off;
        x = base + left;
        for (; x + (float)dash < right; x += (float)dash) {
            cam->MoveTo2D(x, y, 0u);
            cam->LineTo2D(x + half, y, 0u);
        }
        if (x < right) {
            float len = half < right - x ? half : right - x;
            cam->MoveTo2D(x, y, 0u);
            cam->LineTo2D(len + x, y, 0u);
        }
    }
    {   y = bottom;  // bottom edge
        float s = right - start;
        cam->MoveTo2D(s, y, 0u);
        cam->LineTo2D(s - first, y, 0u);
        x = right - off - (float)dash;
        for (; x - (float)dash > left; x -= (float)dash) {
            cam->MoveTo2D(x, y, 0u);
            cam->LineTo2D(x - half, y, 0u);
        }
        if (x > left) {
            float len = half < x - left ? half : x - left;
            cam->MoveTo2D(x, y, 0u);
            cam->LineTo2D(x - len, y, 0u);
        }
    }
    {   x = left;  // left edge
        float s = start + bottom;
        cam->MoveTo2D(x, s, 0u);
        cam->LineTo2D(x, s + first, 0u);
        y = base + bottom;
        for (; y + (float)dash < top; y += (float)dash) {
            cam->MoveTo2D(x, y, 0u);
            cam->LineTo2D(x, y + half, 0u);
        }
        if (y < top) {
            float len = half < top - y ? half : top - y;
            cam->MoveTo2D(x, y, 0u);
            cam->LineTo2D(x, len + y, 0u);
        }
    }
    {   x = right;  // right edge
        float s = top - start;
        cam->MoveTo2D(x, s, 0u);
        cam->LineTo2D(x, s - first, 0u);
        y = top - off - (float)dash;
        for (; y - (float)dash > bottom; y -= (float)dash) {
            cam->MoveTo2D(x, y, 0u);
            cam->LineTo2D(x, y - half, 0u);
        }
        if (y > bottom) {
            float len = half < y - bottom ? half : y - bottom;
            cam->MoveTo2D(x, y, 0u);
            cam->LineTo2D(x, y - len, 0u);
        }
    }
    cam->EndLines();
}
// Moves an item along key frames (its target is &item->m_x).  Private to this file: the header only
// declares CreateMoveController, which returns the base type.
struct MenuMoveController : sVectorController {
    int m_doneMsg;          // +0x5c
    MenuMoveController(int msg) : sVectorController(0) { m_doneMsg = msg; }
    MenuItem* Item() { return (MenuItem*)((char*)target - 0x78); }
    virtual void Action(float t);
    virtual void Stop();
};
// FUNCTION: SH3 0x004cbfa0
void MenuMoveController::Action(float t)
{
    if (running)
        g_MenuInput.Lock();
    sKeyController::Action(t);
}

// FUNCTION: SH3 0x004cbfd0
void MenuMoveController::Stop()
{
    MenuItem* item = Item();
    if (running)
        item->m_parent->Message(m_doneMsg, item->ID[0], 0);
    sController::Stop();
}


// FUNCTION: SH3 0x004cc000
sVectorController* CreateMoveController(float (*keys)[4], int n, float sx, float sy, float sz, int msg)
{
    char fmt[2];
    fmt[0] = 0;
    fmt[1] = 2;
    MenuMoveController* ctl = new(__FILE__, __LINE__) MenuMoveController(msg); // @line 670
    ctl->CreateKeys(n, fmt, 0xc);
    for (int i = 0; i < n; i++) {
        ctl->keyTimes[i] = keys[i][0];
        SetVec3(ctl->keyValues + i * 3, sx * keys[i][1], sy * keys[i][2], sz * keys[i][3]);
    }
    return ctl;
}

// FUNCTION: SH3 0x004cc1a0
void MenuTimerController::Action(float t)
{
    t = m_left - t;
    m_left = t;
    if (t <= 0) {
        if (m_loop)
            m_left = t + m_period;
        else
            Stop();
        if (((sRefTarget*)target)->IsKindOf(0x12)) {
            ((sController*)target)->Reset();
            return;
        }
        ((sRefTarget*)target)->Message(m_msg, 0, 0);
    }
}

// FUNCTION: SH3 0x004cc210
void MenuTimerController::Reset()
{
    sController::Reset();
    m_left = m_period;
}

// MenuTexName's destructor.  Its standalone copy is not in sh3.exe (inlined into the scalar deleting destructor
// below, the copy dropped by /OPT:REF); cl emits ??_GMenuTexName right behind it: 0x4cc230, after Reset.
MenuTexName::~MenuTexName()
{
    if (fileName)
        EngFree(fileName);
}
// FUNCTION: SH3 0x004cc230
// MenuTexName's scalar deleting destructor (compiler generated)

// Drops this object's reference of material i.  m_mats[i] is read again at each use (sh3.exe keeps no copy of
// the pointer).  Defined behind its two users, SetBitmap and Free: both are compiled in the end phase, behind
// Ease (order evidence, TU_MAP.md "Function order").
inline void MenuMaterials::ReleaseMat(int i)
{
    if (m_mats[i]) {
        int refs = m_mats[i]->refcount;
        m_mats[i]->DeleteMe();
        if (refs < 2)
            m_mats[i] = 0;
    }
}




// FUNCTION: SH3 0x004cca70
// MenuItem::GetClassID - inline in menubase.h
// FUNCTION: SH3 0x004cca80
// MenuItem::IsKindOf - inline in menubase.h

// FUNCTION: SH3 0x004ccab0
MenuItem::MenuItem(MenuItem& from, MenuItem* parent)
    : sRefTarget(from), MenuMaterials(*(MenuMaterials*)&from), MenuText(*(MenuText*)&from)
{
    MenuItem* src = &from;
    m_parent = parent;
    if (parent)
        Link((sAutoList**)&parent->m_children);
    ID[0] = src->ID[0];
    ID[1] = src->ID[1];
    m_children = 0;
    for (MenuItem* c = src->m_children; c; c = (MenuItem*)c->next) {
        if (!c->next) {
            // clone the children in reverse order: Link() prepends
            do {
                c->CloneItem(this);
                if (c == src->m_children)
                    break;
                c = (MenuItem*)((char*)c->pprev - 4);
            } while (c);
            break;
        }
    }
    m_tint[0] = src->m_tint[0];
    m_tint[1] = src->m_tint[1];
    m_tint[2] = src->m_tint[2];
    m_tint[3] = src->m_tint[3];
    m_fadeSpeed = src->m_fadeSpeed;
    m_70 = src->m_70;
    m_74 = src->m_74;
    m_x = src->m_x;
    m_y = src->m_y;
    m_z = src->m_z;
    m_w = src->m_w;
    m_h = src->m_h;
    m_state = src->m_state;
    memset(m_anim, 0, sizeof(m_anim));   // item 17: sh3.exe's `xor ecx,ecx / lea edx,[esi+0x90]` pair; two
                                         // separate zero stores made cl cache 0 in ebp for the whole function
    m_from[0] = src->m_from[0];
    m_from[1] = src->m_from[1];
    m_from[2] = src->m_from[2];
    m_to[0] = src->m_to[0];
    m_to[1] = src->m_to[1];
    m_to[2] = src->m_to[2];
    m_fromW = src->m_fromW;
    m_toW = src->m_toW;
    m_fromH = src->m_fromH;
    m_toH = src->m_toH;
    m_moveT = 0;
    m_moveSpeed = src->m_moveSpeed;
}

// FUNCTION: SH3 0x004ccc80
MenuItem::~MenuItem()
{
    while (m_children)
        SafeDelete(m_children);

    if (g_MenuFocus_p3 == this)
        g_MenuFocus_p3 = 0;
    STAB_DO(if (g_MenuHover_m5 == this) g_MenuHover_m5 = 0; if ((void*)g_MenuTipControl_z5 == (void*)this) g_MenuTipControl_z5 = 0; if (g_MenuInput.m_modal == this) g_MenuInput.RestoreModal(); if (g_MenuInput.m_prevModal == this) g_MenuInput.m_prevModal = 0; if (g_MenuInput.m_modal == this) g_MenuInput.m_modal = 0) }   // UI-13

// FUNCTION: SH3 0x004cccf0
// MenuItem's scalar deleting destructor (compiler generated)

// FUNCTION: SH3 0x004cc900
// MenuMoveController's scalar deleting destructor (compiler generated)

// FUNCTION: SH3 0x004caf10 -- inline in menubase.h; fileName is stored inside the strcpy argument (FITTED order)
// MenuTexName::MenuTexName - inline in menubase.h (the copy in sh3.exe comes from menumanagers.obj)

// FUNCTION: SH3 0x004caf80
// MenuTexName::IsKindOf - inline in menubase.h

// menubase.obj's only .bss (0x566058).  Defined here, where its constructor is not
// visible: next to the constructor (menumanagers.cpp) cl would initialise the vfptr
// statically and put the object in .data.
// FUNCTION: SH3 0x0051b6c0
// FUNCTION: SH3 0x0051ccb0
// (its dynamic initializer and the atexit destructor stub, in .text$yc/.text$yd)
CMenuStrings g_MenuStrings;
