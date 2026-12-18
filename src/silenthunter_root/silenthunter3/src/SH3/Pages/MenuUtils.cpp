// MenuUtils.cpp -- menu helpers: menu key characters, 2D line shapes, labels and the
// position / date / time strings.  TU name reconstructed; code 0x446480-0x448d4f,
// .rdata 0x520a24-0x520aef.  sh3.exe.  All drawing helpers take screen (viewport) coordinates
// in pixels, y up, and colours as 0xRRGGBBAA; angles are in radians unless named heading.
#include "PagesC_ext.h"
#include <ctype.h>
#include <math.h>
#include "MenuUtils.h"
#include "../../Stability/Stability.h"
// .bss of this TU: 0x5471b8 keys, 0x5471c0 g_MarkerMaterial (dynamic), 0x547268 FormatPosition's static buffer.
char g_MenuHotKeys[3];                     // 0x5471b8  HighlightChar, ActivateGroup, DeactivateGroup

sMaterial g_MarkerMaterial(0xfffffffe, 0, 0, 0, 0, 0, NULL, NULL);   // 0x5471c0; dynamic init 0x51b270, atexit dtor 0x51c890

// ---- map grid names (Menu/MapGrid.cpp)
#include "../../Menu/MapGrid.h"     // CMapGrid::GetName 0x49f980, g_pMapGrid

// Menu keys: special characters inside menu item *names* (not their visible texts) link the
// items to each other.  [Settings] of the menu ini sets them (defaults '&', '>', '<'):
// HighlightChar (key 0: an item to frame when it has the focus; the layout page's highlight),
// ActivateGroup (key 1: the name of a group / menu to open), DeactivateGroup (key 2: a menu
// and its entries).  The text after a key character, up to the next key character, is the
// key name of the target; FindItemByKeyName finds the item whose name ends in that key name.
// FUNCTION: SH3 0x00446480
void LoadMenuKeySettings(CIniFile* ini)
{
    g_MenuHotKeys[0] = *ini->GetPrivateProfileStringPtr("Settings", "HighlightChar", "&");
    g_MenuHotKeys[1] = *ini->GetPrivateProfileStringPtr("Settings", "ActivateGroup", ">");
    g_MenuHotKeys[2] = *ini->GetPrivateProfileStringPtr("Settings", "DeactivateGroup", "<");
}

// FUNCTION: SH3 0x004464e0
char* FindMenuKey(char* text, int which)
{
    while (text && *text) {
        if (*text == g_MenuHotKeys[which])
            return text + 1;
        text++;
    }
    return NULL;
}

// FUNCTION: SH3 0x00446510
bool IsMenuKey(char c, int which)
{
    if (which < 3)
        return c == g_MenuHotKeys[which];
    for (int i = 0; i < 3; i++)
        if (c == g_MenuHotKeys[i])
            return true;
    return false;
}

// FUNCTION: SH3 0x00446550
MenuItem* FindItemByKeyName(char* name, MenuItem* item)
{
    MenuItem* found = NULL;
    char* s = item->name;
    if (s) {
        bool key = false;
        char* p = item->name + strlen(s);
        for (; p && p > s && !key; p--) {
            for (int i = 0; i < 3; i++) {
                if (*p == g_MenuHotKeys[i]) {
                    p++;
                    key = true;
                    break;
                }
            }
        }
        if (strcmp(p, name) == 0)
            return item;
    }
    for (MenuItem* c = item->m_children; c; c = (MenuItem*)c->next) {
        found = FindItemByKeyName(name, c);
        if (found)
            break;
    }
    return found;
}

// FUNCTION: SH3 0x00446610
CThickLine::CThickLine()
{
    sPoint pts[4] = {
        { 0, 0, 0, 1, 1, 1, 1, 0, 0 },
        { 0, 0, 0, 1, 1, 1, 1, 0, 1 },
        { 0, 0, 0, 1, 1, 1, 1, 1, 1 },
        { 0, 0, 0, 1, 1, 1, 1, 1, 0 },
    };
    memcpy(m_pts, pts, sizeof(pts));
    for (int i = 0; i < 4; i++)
        m_list[i] = &m_pts[i];
    m_alpha = 1.0f;
    m_u = 0;
    m_uScale = 1.0f;
}

// FUNCTION: SH3 0x00446820
void DrawLine(sCamera* cam, float x0, float y0, float x1, float y1, unsigned int color)
{
    cam->BeginLines(false);
    cam->MoveTo2D(x0, y0, color);
    cam->LineTo2D(x1, y1, 0u);
    cam->EndLines();
}

// FUNCTION: SH3 0x00446870
void DrawCrossMark(sCamera* cam, float x, float y, float size, unsigned int color, bool diagonal)
{
    cam->BeginLines(false);
    if (diagonal) {
        cam->MoveTo2D(x - size, y - size, color);
        cam->LineTo2D(x + size, y + size, 0u);
        cam->MoveTo2D(x + size, y - size, color);
        cam->LineTo2D(x - size, y + size, 0u);
    } else {
        cam->MoveTo2D(x - size, y, color);
        cam->LineTo2D(x + size, y, 0u);
        cam->MoveTo2D(x, y - size, color);
        cam->LineTo2D(x, y + size, 0u);
    }
    cam->EndLines();
}

// FUNCTION: SH3 0x00446980
void DrawCross(sCamera* cam, float x, float y, float size, float gap, unsigned int color)
{
    cam->BeginLines(false);
    cam->MoveTo2D(x - size, y, color);
    cam->LineTo2D(x - gap, y, 0u);
    cam->MoveTo2D(x + size, y, color);
    cam->LineTo2D(x + gap, y, 0u);
    cam->MoveTo2D(x, y - size, color);
    cam->LineTo2D(x, y - gap, 0u);
    cam->MoveTo2D(x, y + size, color);
    cam->LineTo2D(x, y + gap, 0u);
    cam->EndLines();
}

// FUNCTION: SH3 0x00446a60
void DrawFlag(sCamera* cam, float x, float y, float w, float h, unsigned int color)
{
    cam->BeginLines(true);
    cam->MoveTo2D(x, y, color);
    cam->LineTo2D(x, y + h, 0u);
    cam->LineTo2D(x + w, y + h * 0.75f, 0u);
    cam->LineTo2D(x, y + h * 0.5f, 0u);
    cam->EndLines();
}

// FUNCTION: SH3 0x00446af0
void DrawDiamond(sCamera* cam, float x, float y, float size, unsigned int color)
{
    cam->BeginLines(true);
    cam->MoveTo2D(x + size, y, color);
    cam->LineTo2D(x, y + size, 0u);
    cam->LineTo2D(x - size, y, 0u);
    cam->LineTo2D(x, y - size, 0u);
    cam->LineTo2D(x + size, y, 0u);
    cam->EndLines();
}

// FUNCTION: SH3 0x00446b90
void DrawCircle(sCamera* cam, float x, float y, float r, unsigned int color, float step)
{
    cam->BeginLines(true);
    float a = -step;
    cam->MoveTo2D((float)((x87float)fastcos(a) * r + x), (float)((x87float)fastsin(a) * r + y), color);
    for (a = 0; a < 6.283185f; a += step)
        cam->LineTo2D((float)((x87float)fastcos(a) * r + x), (float)((x87float)fastsin(a) * r + y), 0u);
    cam->EndLines();
}

// FUNCTION: SH3 0x00446c50
void DrawMarker(sCamera* cam, float x, float y, float size, unsigned int color, int dir, bool filled)
{
    if (filled) {
        float r = (float)(color >> 24) * (1.0f / 255.0f);
        float g = (float)((color >> 16) & 0xff) * (1.0f / 255.0f);
        float b = (float)((color >> 8) & 0xff) * (1.0f / 255.0f);
        float a = (float)(color & 0xff) * (1.0f / 255.0f);
        sPoint pts[3] = {
            { x, y, 0, r, g, b, a, 0, 0 },
            { x, y, 0, r, g, b, a, 0, 0 },
            { x, y, 0, r, g, b, a, 0, 0 },
        };
        sPoint* list[3] = { &pts[0], &pts[1], &pts[2] };
        switch (dir) {
        case 0:
            pts[1].x += 2.0f * size;
            pts[1].y -= size;
            pts[2].x += 2.0f * size;
            pts[2].y += size;
            break;
        case 1:
            pts[1].x -= 2.0f * size;
            pts[1].y -= size;
            pts[2].x -= 2.0f * size;
            pts[2].y += size;
            break;
        case 2:
            pts[1].x -= size;
            pts[1].y -= 2.0f * size;
            pts[2].x += size;
            pts[2].y -= 2.0f * size;
            break;
        case 3:
            pts[1].x -= size;
            pts[1].y += 2.0f * size;
            pts[2].x += size;
            pts[2].y += 2.0f * size;
            break;
        }
        cam->BeginDrawPrimitive(&g_MarkerMaterial, 3, false);
        cam->DrawPrimitive(list, true);
        cam->EndDrawPrimitive();
        return;
    }
    cam->BeginLines(true);
    cam->MoveTo2D(x, y, color);
    switch (dir) {
    case 0:
        cam->LineTo2D(x + 2.0f * size, y - size, 0u);
        cam->LineTo2D(x + 2.0f * size, y + size, 0u);
        break;
    case 1:
        cam->LineTo2D(x - 2.0f * size, y - size, 0u);
        cam->LineTo2D(x - 2.0f * size, y + size, 0u);
        break;
    case 2:
        cam->LineTo2D(x - size, y + 2.0f * size, 0u);
        cam->LineTo2D(x + size, y + 2.0f * size, 0u);
        break;
    case 3:
        cam->LineTo2D(x - size, y - 2.0f * size, 0u);
        cam->LineTo2D(x + size, y - 2.0f * size, 0u);
        break;
    }
    cam->LineTo2D(x, y, 0u);
    cam->EndLines();
}

// FUNCTION: SH3 0x00447100
void DrawRotatedSprite(sCamera* cam, sMaterial* mat, float x, float y, float c, float s, Quat* color)
{
    if (cam && mat) {
        float w = mat->textures[0]->width * 0.25f;
        float h = mat->textures[0]->height * 0.25f;
        sPoint pts[4] = {
            { c * h + x - w * s, w * c + h * s + y, 0, color->x, color->y, color->z, color->w, 0, 0 },
            { w * s + c * h + x, y + h * s - w * c, 0, color->x, color->y, color->z, color->w, 1, 0 },
            { w * s + (x - c * h), (y - h * s) - w * c, 0, color->x, color->y, color->z, color->w, 1, 1 },
            { (x - c * h) - w * s, (y - h * s) + w * c, 0, color->x, color->y, color->z, color->w, 0, 1 },
        };
        sPoint* list[4] = { &pts[0], &pts[1], &pts[2], &pts[3] };
        cam->BeginDrawPrimitive(mat, 4, false);
        cam->DrawPrimitive(list, true);
        cam->EndDrawPrimitive();
    }
}

// FUNCTION: SH3 0x004473e0
void DrawDial(sCamera* cam, MenuItem* item, float value, float scale, float alpha)
{
    if (!item || !item->m_mats[0] || !item->m_mats[0]->textures[0])
        return;
    item->m_alpha = 0;
    float x;
    float y;
    float u;
    float v;
    float du;
    float dv;
    float rgb[3];   // the tint scaled by `scale`
    item->GetAbsPos(&x, &y);
    sMaterial* mat = item->m_mats[0];
    sTexture* tex = mat->textures[0];
    u = value * item->m_uv[0][2] + item->m_uv[0][0];
    v = item->m_uv[0][1];
    du = item->m_w / tex->width;
    dv = item->m_h / tex->height;
    rgb[0] = scale * item->m_tint[0];
    rgb[1] = scale * item->m_tint[1];
    rgb[2] = scale * item->m_tint[2];
    cam->BeginDrawPrimitive(mat, 3, true);

    sPoint pts[6] = {
        { x, y - item->m_h, -1.0f, rgb[0], rgb[1], rgb[2], alpha, u - du * 0.5f, dv + v },
        { x, y, -1.0f, rgb[0], rgb[1], rgb[2], alpha, u - du * 0.5f, v },
        { item->m_w * 0.5f + x, y - item->m_h, -1.0f, item->m_tint[0], item->m_tint[1], item->m_tint[2], 1.0f, u, dv + v },
        { item->m_w * 0.5f + x, y, -1.0f, item->m_tint[0], item->m_tint[1], item->m_tint[2], 1.0f, u, v },
        { x + item->m_w, y - item->m_h, -1.0f, rgb[0], rgb[1], rgb[2], alpha, du * 0.5f + u, dv + v },
        { x + item->m_w, y, -1.0f, rgb[0], rgb[1], rgb[2], alpha, du * 0.5f + u, v },
    };
    sPoint* list[7] = { &pts[0], &pts[1], &pts[2], &pts[3], &pts[4], &pts[5], NULL };
    cam->DrawPrimitive(list, true);
    cam->EndDrawPrimitive();
}

// FUNCTION: SH3 0x00447870
char* GetTorpedoName(int type)
{
    switch (type) {
    case 0: return "O";
    case 1: return "I";
    case 2: return "II";
    case 3: return "III";
    case 4: return "IV";
    case 5: return "V";
    case 6: return "VI";
    case 7: return "VII";
    case 8: return "VIII";
    case 9: return "IX";
    }
    return "";
}

// FUNCTION: SH3 0x004478f0
char* ParseIntList(char** p, int* value)
{
    if (!*p)
        return NULL;
    *value = atoi(*p);
    if (StabOn()) {   // audit3 lead (A): atoi reads a sign, the loop below did not step over it: the caller (LoadSalvos) never ended on "+2" / "-1"
        while (isspace((unsigned char)**p))
            (*p)++;
        if (**p == '+' || **p == '-')
            (*p)++;
    }
    while (isdigit(**p) || isspace(**p))
        (*p)++;
    if (**p == ',')
        (*p)++;
    return **p ? *p : NULL;
}

// FUNCTION: SH3 0x00447960
void SplitDegrees(float v, int* deg, int* min, int* sec)
{
    float a = (float)fabs(v);
    a = (float)((a - floor(a)) * 60.0f);
    float s = (float)((a - floor(a)) * 60.0f);
    *deg = (int)v;
    *min = (int)a;
    *sec = (int)s;
}

// Square root and reciprocal approximations on the float bits.
inline float FastSqrtM(float x)
{
    *(unsigned int*)&x = (*(unsigned int*)&x >> 1) + 0x1fbc4b00;
    return x;
}
inline float MapUnitsToDeg(double v) { return (float)(v * (1.0 / 120000.0)); }   // our name; compiled here, so its double (0x520aa0) is the COMDAT after GetTorpedoName's strings
inline float FastRcpM(float x)
{
    *(int*)&x = 0x7ef0d000 - *(int*)&x;
    return x;
}

// FUNCTION: SH3 0x004479d0
void CThickLine::Init(float texLen, float width, float r, float g, float b, float a)
{
    m_width = width;
    m_u = 0;
    m_uScale = 1.0f / texLen;
    for (int i = 0; i < 4; i++) {
        m_pts[i].r = r;
        m_pts[i].g = g;
        m_pts[i].b = b;
        m_pts[i].a = a;
    }
    m_alpha = a;
}

// FUNCTION: SH3 0x00447a90
sPoint** CThickLine::Segment(float x0, float y0, float x1, float y1, float a0, float a1)
{
    float dx = x0 - x1;
    float dy = y0 - y1;
    float len = FastSqrtM(dx * dx + dy * dy);
    float rcp = FastRcpM(len);
    m_pts[0].v = m_pts[3].v = 0;
    m_pts[1].v = m_pts[2].v = 1.0f;
    float f = (2.0f - rcp * len) * m_width * rcp;
    float o[2];
    o[0] = f * dx * 0.5f;
    o[1] = f * dy * 0.5f;
    m_pts[0].x = x0 - o[1];
    m_pts[0].y = o[0] + y0;
    m_pts[1].x = x0 + o[1];
    m_pts[1].y = y0 - o[0];
    m_pts[2].x = x1 + o[1];
    m_pts[2].y = y1 - o[0];
    m_pts[3].x = x1 - o[1];
    m_pts[3].y = o[0] + y1;
    m_pts[0].u = m_pts[1].u = m_u;
    m_pts[2].u = m_pts[3].u = m_u = len * m_uScale + m_u;
    if (a0 >= 0.0f && a0 <= 1.0f)
        m_pts[0].a = m_pts[1].a = a0 * m_alpha;
    if (a1 >= 0.0f && a1 <= 1.0f)
        m_pts[2].a = m_pts[3].a = a1 * m_alpha;
    return m_list;
}

// FUNCTION: SH3 0x00447c20
sPoint** CThickLine::Continue(float x, float y, float a)
{
    float dx = m_pts[3].x - x;
    float dy = m_pts[3].y - y;
    float len = FastSqrtM(dx * dx + dy * dy);
    float rcp = FastRcpM(len);
    m_pts[0].x = m_pts[3].x;
    m_pts[0].y = m_pts[3].y;
    m_pts[1].x = m_pts[2].x;
    m_pts[1].y = m_pts[2].y;
    m_pts[0].v = m_pts[3].v = 0;
    m_pts[1].v = m_pts[2].v = 1.0f;
    float f = (2.0f - rcp * len) * m_width * rcp;
    float o[2];
    o[0] = f * dx * 0.5f;
    o[1] = f * dy * 0.5f;
    m_pts[2].x = x + o[1];
    m_pts[2].y = y - o[0];
    m_pts[3].x = x - o[1];
    m_pts[3].y = o[0] + y;
    m_pts[0].u = m_pts[1].u = m_u;
    m_pts[2].u = m_pts[3].u = m_u = len * m_uScale + m_u;
    if (a >= 0.0f && a <= 1.0f) {
        m_pts[0].a = m_pts[2].a;
        m_pts[1].a = m_pts[3].a;
        m_pts[2].a = m_pts[3].a = a * m_alpha;
    }
    return m_list;
}

// FUNCTION: SH3 0x00447d80
void CThickLine::DrawSegment(sCamera* cam, float x0, float y0, float x1, float y1, float a0, float a1)
{
    cam->DrawPrimitive(Segment(x0, y0, x1, y1, a0, a1), true);
}

// FUNCTION: SH3 0x00447dc0
void CThickLine::DrawCircle(sCamera* cam, float x, float y, float r, float step)
{
    float y1 = (float)((x87float)fastsin(0.0f) * r + y);
    float x1 = (float)((x87float)fastcos(0.0f) * r + x);
    float a = -step;
    float y0 = (float)((x87float)fastsin(a) * r + y);
    float x0 = (float)((x87float)fastcos(a) * r + x);
    cam->DrawPrimitive(Segment(x0, y0, x1, y1, -1.0f, -1.0f), true);
    for (float b = step; b < 6.283185f; b += step) {
        float py = (float)((x87float)fastsin(b) * r + y);
        float px = (float)((x87float)fastcos(b) * r + x);
        cam->DrawPrimitive(Continue(px, py, -1.0f), true);
    }
}

// FUNCTION: SH3 0x00447ef0
void CThickLine::DrawArc(sCamera* cam, float x, float y, float r, float a0, float a1, float step, bool radii)
{
    float x0 = (float)((x87float)fastcos(a0) * r + x);
    float y0 = (float)((x87float)fastsin(a0) * r + y);
    float x1 = (float)((x87float)fastcos(a1) * r + x);
    float y1 = (float)((x87float)fastsin(a1) * r + y);
    if (radii) {
        cam->DrawPrimitive(Segment(x, y, x0, y0, -1.0f, -1.0f), true);
        cam->DrawPrimitive(Segment(x, y, x1, y1, -1.0f, -1.0f), true);
    }
    if (fabs(a1 - a0) <= step) {
        cam->DrawPrimitive(Segment(x0, y0, x1, y1, -1.0f, -1.0f), true);
        return;
    }
    if (a0 <= a1) {
        float a = a0 + step;
        float py = (float)((x87float)fastsin(a) * r + y);
        float px = (float)((x87float)fastcos(a) * r + x);
        cam->DrawPrimitive(Segment(x0, y0, px, py, -1.0f, -1.0f), true);
        for (a += step; a < a1; a += step) {
            float py = (float)((x87float)fastsin(a) * r + y);
            float px = (float)((x87float)fastcos(a) * r + x);
            cam->DrawPrimitive(Continue(px, py, -1.0f), true);
        }
        cam->DrawPrimitive(Continue(x1, y1, -1.0f), true);
    } else {
        float a = a0 - step;
        float py = (float)((x87float)fastsin(a) * r + y);
        float px = (float)((x87float)fastcos(a) * r + x);
        cam->DrawPrimitive(Segment(x0, y0, px, py, -1.0f, -1.0f), true);
        for (a -= step; a > a1; a -= step) {
            float py = (float)((x87float)fastsin(a) * r + y);
            float px = (float)((x87float)fastcos(a) * r + x);
            cam->DrawPrimitive(Continue(px, py, -1.0f), true);
        }
        cam->DrawPrimitive(Continue(x1, y1, -1.0f), true);
    }
}

// FUNCTION: SH3 0x00448200
void CThickLine::DrawArc(sCamera* cam, float x, float y, float r, float a0, float a1, float step)
{
    float x0 = (float)((x87float)fastcos(a0) * r + x);
    float y0 = (float)((x87float)fastsin(a0) * r + y);
    float x1 = (float)((x87float)fastcos(a1) * r + x);
    float y1 = (float)((x87float)fastsin(a1) * r + y);
    if (fabs(a1 - a0) <= step) {
        cam->DrawPrimitive(Segment(x0, y0, x1, y1, -1.0f, -1.0f), true);
        return;
    }
    if (a0 <= a1) {
        a0 += step;
        float py = (float)((x87float)fastsin(a0) * r + y);
        float px = (float)((x87float)fastcos(a0) * r + x);
        cam->DrawPrimitive(Segment(x0, y0, px, py, -1.0f, -1.0f), true);
        for (a0 += step; a0 < a1; a0 += step) {
            float py = (float)((x87float)fastsin(a0) * r + y);
            float px = (float)((x87float)fastcos(a0) * r + x);
            cam->DrawPrimitive(Continue(px, py, -1.0f), true);
        }
        cam->DrawPrimitive(Continue(x1, y1, -1.0f), true);
    } else {
        a0 -= step;
        float py = (float)((x87float)fastsin(a0) * r + y);
        float px = (float)((x87float)fastcos(a0) * r + x);
        cam->DrawPrimitive(Segment(x0, y0, px, py, -1.0f, -1.0f), true);
        for (a0 -= step; a0 > a1; a0 -= step) {
            float py = (float)((x87float)fastsin(a0) * r + y);
            float px = (float)((x87float)fastcos(a0) * r + x);
            cam->DrawPrimitive(Continue(px, py, -1.0f), true);
        }
        cam->DrawPrimitive(Continue(x1, y1, -1.0f), true);
    }
}

// FUNCTION: SH3 0x004484e0
void DrawArcLine(sCamera* cam, float x, float y, float r, float a0, float a1, unsigned int color, float step)
{
    float x0 = (float)((x87float)fastcos(a0) * r + x);
    float y0 = (float)((x87float)fastsin(a0) * r + y);
    float x1 = (float)((x87float)fastcos(a1) * r + x);
    float y1 = (float)((x87float)fastsin(a1) * r + y);
    cam->BeginLines(true);
    cam->MoveTo2D(x0, y0, color);
    if (fabs(a1 - a0) > step) {
        if (a0 <= a1) {
            for (a0 += step; a0 < a1; a0 += step)
                cam->LineTo2D((float)((x87float)fastcos(a0) * r + x), (float)((x87float)fastsin(a0) * r + y), color);
        } else {
            for (a0 -= step; a0 > a1; a0 -= step)
                cam->LineTo2D((float)((x87float)fastcos(a0) * r + x), (float)((x87float)fastsin(a0) * r + y), color);
        }
    }
    cam->LineTo2D(x1, y1, color);
    cam->EndLines();
}

// FUNCTION: SH3 0x00448680
void DrawArrow(sCamera* cam, float x0, float y0, float x1, float y1, unsigned int color, float size)
{
    float dx = x1 - x0;
    float dy = y1 - y0;
    float inv = 1.0f / FastSqrtM(dx * dx + dy * dy);
    float ax = inv * dx * size;
    size = inv * dy * size;
    cam->BeginLines(true);
    cam->MoveTo2D(x0, y0, color);
    cam->LineTo2D(x1, y1, 0u);
    float by = y1 - size;
    float hx = ax * 0.5f;
    float bx = x1 - ax;
    float hy = size * 0.5f;
    cam->MoveTo2D(bx - hy, hx + by, color);
    cam->LineTo2D(x1, y1, 0u);
    cam->LineTo2D(bx + hy, by - hx, 0u);
    cam->EndLines();
}

// FUNCTION: SH3 0x004487b0
void DrawLabel(sCamera* cam, char* text, float x, float y, unsigned int color, unsigned int flags)
{
    if (flags & 2)
        x -= 400.0f;
    else if (flags & 1)
        x -= 200.0f;
    g_pMenuFonts->GetFont(7)->Render(cam, x, y, 400.0f, 16.0f, text, (unsigned short)flags,
                                                           color, 1.0f, 1.0f, 0, 0, 0, 0u);
}

// FUNCTION: SH3 0x00448830
void DrawValue(sCamera* cam, float value, float x, float y, unsigned int color, unsigned int flags,
               char* suffix, int precision)
{
    char buf[32];
    STAB_DO(char t[0x200]; sprintf(t, "%.*f%s", StabClamp(precision, 0, 20), value, suffix); StabCopy(buf, t, sizeof(buf))) STAB_ORIG(sprintf(buf, "%.*f%s", precision, value, suffix))   // SH3A-37: cut to buf[32]
    if (flags & 2)
        x -= 100.0f;
    else if (flags & 1)
        x -= 50.0f;
    if (flags & 8)
        y += 32.0f;
    else if (flags & 4)
        y += 16.0f;
    g_pMenuFonts->GetFont(7)->Render(cam, x, y, 100.0f, 32.0f, buf, (unsigned short)flags,
                                                           color, 1.0f, 1.0f, 0, 0, 0, 0u);
}

// A countdown as mm:ss with the seconds rounded down to tens (at least 00:01 shown), for
// 1..5998 s; otherwise the string 0x7fe.  flags 1 / 2 centre / right-align, 4 / 8 move down.
// FUNCTION: SH3 0x00448900
void DrawClock(sCamera* cam, int seconds, float x, float y, unsigned int color, unsigned int flags)
{
    char buf[32] = "";
    if (seconds > 0 && seconds < 5999) {
        int min = seconds / 60;
        seconds -= min * 60;
        int sec = seconds / 10 * 10;
        if (min == 0 && sec == 0)
            sec = 1;
        sprintf(buf, "%02d:%02d", min, sec);
    } else {
        STAB_DO(StabCopy(buf, g_MenuStrings.GetString(0x7fe) ? g_MenuStrings.GetString(0x7fe) : "", sizeof(buf))) STAB_ORIG(strcpy(buf, g_MenuStrings.GetString(0x7fe)))   // SH3A-37: a long translation cut to buf[32]
    }
    if (flags & 2)
        x -= 100.0f;
    else if (flags & 1)
        x -= 50.0f;
    if (flags & 8)
        y += 32.0f;
    else if (flags & 4)
        y += 16.0f;
    g_pMenuFonts->GetFont(7)->Render(cam, x, y, 100.0f, 32.0f, buf, (unsigned short)flags,
                                                           color, 1.0f, 1.0f, 0, 0, 0, 0u);
}

// The 16-point compass name of a heading in degrees (heading * 16 / 360, rounded, modulo 16;
// strings 0x83e..0x84d).
// FUNCTION: SH3 0x00448a50
char* GetCompassName(float heading)
{
    STAB_DO(if (heading < -1e7f) { double r = fmod((double)heading, 360.0); heading = r != r ? 0.0f : (float)(r < 0 ? r + 360.0 : r); }) while (heading < 0)   // GA-14: -inf never leaves the loop (-> 0) and a huge negative takes ages: fmod gives the loop's exact sum
        heading += 360.0f;
    heading = heading * 0.044444446f + 8388608.0f;
    return g_MenuStrings.GetString((*(unsigned char*)&heading & 0xf) + 0x83e);
}

// A world position (map units, converted with MapUnitsToDeg) as degrees and minutes with
// hemisphere letters, or with `grid` the naval grid square name (CMapGrid) when there is one.
// Note: the "latitude" label is printed with the x (east-west) value and vice versa, as in
// sh3.exe.  Returns a static buffer.
// FUNCTION: SH3 0x00448aa0
char* FormatPosition(double x, double y, bool grid)
{   static char g_PositionText[0x80];   // 0x547268: a function-local static; only this function uses it
    g_PositionText[0] = 0;
    float fx = MapUnitsToDeg(x);
    float fy = MapUnitsToDeg(y);
    char* ew = fx > 0 ? g_MenuStrings.GetString(0x842) : g_MenuStrings.GetString(0x84a);
    char* ns = fy > 0 ? g_MenuStrings.GetString(0x83e) : g_MenuStrings.GetString(0x846);
    char* name = NULL;
    if (g_pMapGrid)
        name = g_pMapGrid->GetName(fx, fy);
    if (!stricmp(name, "NO GRID"))
        name = NULL;
    int xd, xm, xs, yd, ym, ys;
    SplitDegrees(fx, &xd, &xm, &xs);
    SplitDegrees(fy, &yd, &ym, &ys);
    if (name && grid) {
        sprintf(g_PositionText, "%s %s", g_MenuStrings.GetString(0x10b0), name);
        return g_PositionText;
    }
    char* lon = g_MenuStrings.GetString(0x10af);
    char* lat = g_MenuStrings.GetString(0x10ae);
    sprintf(g_PositionText, "%s %3d\xb0 %02d' %s, %s %3d\xb0 %02d' %s", lat, abs(xd), xm, ew, lon, abs(yd), ym, ns);
    return g_PositionText;
}

// FUNCTION: SH3 0x00448c30
char* FormatDate(unsigned short day, unsigned short month, unsigned short year, char* out)
{
    sprintf(out, "%s %d, %d", g_MenuStrings.GetString(month + 0x2b2), day, year);
    return out;
}

// `date` packed as YYYYMMDD, `time` as FormatTime takes it (SimData.dll); month names are
// strings 0x2b2 + month.
// FUNCTION: SH3 0x00448c70
char* FormatDateTime(int date, int time, char* out)
{
    unsigned short year = (unsigned short)(date / 10000);
    unsigned short month = (unsigned short)((date - date / 10000 * 10000) / 100);
    unsigned short day = (unsigned short)(date - date / 10000 * 10000 - month * 100);
    sprintf(out, "%s %d, %d", g_MenuStrings.GetString(month + 0x2b2), day, year);
    strcat(out, ", ");
    strcat(out, FormatTime(time));
    return out;
}
