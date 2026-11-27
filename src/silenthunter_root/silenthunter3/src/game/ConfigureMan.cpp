// ConfigureMan.cpp -- crew figure rank decorations (Ranks.ini, rank texture material).
// Code 0x5003a0-0x500bff.  The EngAlloc lines (0x60, 0x68) are observable: keep them.
#include <stdio.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "ConfigureMan.h"
#include "../Stability/Stability.h"
// sPoint (DrawPrimitive vertex, 0x3c bytes) comes from Kernel.h.
// Part of sh3.exe (game library).  The 3D crew-member figures wear a rank decoration
// (insignia): DrawRank paints one piece of the shared 256 x 128
// rank texture into the figure's own render-target texture, as described by the figure
// directory's Ranks.ini.  (Line count fixed up to InitRanks: its __LINE__s are in the binary.)

// Shared by all figures; created by InitRanks, destroyed by ReleaseRanks.
static sMaterial *s_rankMaterial;   // 0x5fefb4
static CIniFile *s_ranksIni;        // 0x5fefb8
// Copy the game's light set into the lighting controller of each figure part; 0 switches them off.
// FUNCTION: SH3 0x005003a0
void CCrewFigure::SetLight(SFigureLightSet *lights)
{
    SFigureLightCtl *ctl;
    ctl = STAB_SEL(m_body ? (SFigureLightCtl *)((sRuntimeInstance *)m_body->_unk_0xa0)->FindByID(0, FIGURE_LIGHT_ID, 0) : 0, (SFigureLightCtl *)((sRuntimeInstance *)m_body->_unk_0xa0)->FindByID(0, FIGURE_LIGHT_ID, 0));   // SIM-217: a figure part that is missing
    if (ctl) { if (lights) { ctl->light = lights->parts[0]; ctl->light.enabled = true; } else ctl->light.enabled = false; }
    ctl = STAB_SEL(m_head ? (SFigureLightCtl *)((sRuntimeInstance *)m_head->_unk_0xa0)->FindByID(0, FIGURE_LIGHT_ID, 0) : 0, (SFigureLightCtl *)((sRuntimeInstance *)m_head->_unk_0xa0)->FindByID(0, FIGURE_LIGHT_ID, 0));   // SIM-217: a figure part that is missing
    if (ctl) { if (lights) { ctl->light = lights->parts[1]; ctl->light.enabled = true; } else ctl->light.enabled = false; }
    ctl = STAB_SEL(m_headPart1 ? (SFigureLightCtl *)((sRuntimeInstance *)m_headPart1->_unk_0xa0)->FindByID(0, FIGURE_LIGHT_ID, 0) : 0, (SFigureLightCtl *)((sRuntimeInstance *)m_headPart1->_unk_0xa0)->FindByID(0, FIGURE_LIGHT_ID, 0));   // SIM-217: a figure part that is missing
    if (ctl) { if (lights) { ctl->light = lights->parts[2]; ctl->light.enabled = true; } else ctl->light.enabled = false; }
    ctl = STAB_SEL(m_headPart2 ? (SFigureLightCtl *)((sRuntimeInstance *)m_headPart2->_unk_0xa0)->FindByID(0, FIGURE_LIGHT_ID, 0) : 0, (SFigureLightCtl *)((sRuntimeInstance *)m_headPart2->_unk_0xa0)->FindByID(0, FIGURE_LIGHT_ID, 0));   // SIM-217: a figure part that is missing
    if (ctl) { if (lights) { ctl->light = lights->parts[2]; ctl->light.enabled = true; } else ctl->light.enabled = false; }
    if (m_extra)
    {
        ctl = (SFigureLightCtl *)((sRuntimeInstance *)m_extra->_unk_0xa0)->FindByID(0, FIGURE_LIGHT_ID, 0);
        if (ctl) { if (lights) { ctl->light = lights->parts[3]; ctl->light.enabled = true; } else ctl->light.enabled = false; }
    }
}
// rank -1 only clears the target.  "RANK n": SDim / SCropN = source size / origin in the rank texture (0..1), DDim / DCrop = destination in the figure texture (0..1), Rot = quarter turns.
// FUNCTION: SH3 0x005004d0
void CCrewFigure::DrawRank(int rank, int crop)
{
    if (!m_rankTex || !s_rankMaterial || !s_ranksIni)
        return;

    sCamera cam(0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 20.0f, 0.05f, 0.5f, 1.0f);
    cam.SetRenderTarget(m_rankTex, 0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
    if (!m_rankCleared || rank == -1)
    {
        m_rankCleared = true;
        cam.ClearViewport(1, 0, 0);
        if (rank == -1)
            { STAB_DO(cam.ReleaseRenderTarget()) return; }   // SIM-220: the target is released on this path too
    }

    char section[32];
    char cropKey[32];
    sprintf(section, "RANK %d", rank);
    sprintf(cropKey, "SCrop%d", crop);
    char *sDim = s_ranksIni->GetPrivateProfileStringPtr(section, "SDim", "");
    char *dDim = s_ranksIni->GetPrivateProfileStringPtr(section, "DDim", "");
    char *sCrop = s_ranksIni->GetPrivateProfileStringPtr(section, cropKey, "");
    char *dCrop = s_ranksIni->GetPrivateProfileStringPtr(section, "DCrop", "");
    if (*sCrop && *dCrop && *sDim && *dDim)
    {
        float sw, sh, dw, dh, sx, sy, dx, dy;
        sscanf(sDim, "%f,%f", &sw, &sh);
        sscanf(dDim, "%f,%f", &dw, &dh);
        sscanf(sCrop, "%f,%f", &sx, &sy);
        sscanf(dCrop, "%f,%f", &dx, &dy);
        dx *= m_rankTex->width;
        dy *= m_rankTex->height;
        dw *= m_rankTex->width;
        dh *= m_rankTex->height;
        int rot = s_ranksIni->GetPrivateProfileInt(section, "Rot", 0); STAB_DO(rot = (rot % 4 + 4) % 4)   // SIM-220: a negative Rot indexed u[-n]

        float u[4] = { sx, sx + sw, sx + sw, sx };
        float v[4] = { sy, sy, sy + sh, sy + sh };
        sPoint pv[4] = {
            { dx,      dy + dh, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, u[rot % 4],       v[rot % 4] },
            { dx + dw, dy + dh, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, u[(rot + 1) % 4], v[(rot + 1) % 4] },
            { dx + dw, dy,      0.0f, 1.0f, 1.0f, 1.0f, 1.0f, u[(rot + 2) % 4], v[(rot + 2) % 4] },
            { dx,      dy,      0.0f, 1.0f, 1.0f, 1.0f, 1.0f, u[(rot + 3) % 4], v[(rot + 3) % 4] } };
        sPoint *pts[4] = { &pv[0], &pv[1], &pv[2], &pv[3] };
        cam.BeginDrawPrimitive(s_rankMaterial, 4, false);
        cam.DrawPrimitive(pts, true);
        cam.EndDrawPrimitive();
    }
    cam.ReleaseRenderTarget();
}

// FUNCTION: SH3 0x00500a50
bool InitRanks(const char *dir)
{
    char path[260] = "";
    if (!s_ranksIni)
    {
        sprintf(path, "%s/Ranks.ini", dir);
        s_ranksIni = new(__FILE__, __LINE__) CIniFile(path, false);
    }
    if (!s_rankMaterial)
    {
        // The rank texture holds all decorations; each "RANK n" section of Ranks.ini
        // gives its source (SDim/SCrop) and destination (DDim/DCrop) rectangles.
        sprintf(path, "%s/%s", dir, s_ranksIni->GetPrivateProfileStringPtr("RANKS", "TgaFile", ""));
        sTexture *tex = LoadTgaTexture(path, 1, 5, 0);
        if (!tex || !(s_rankMaterial = new(__FILE__, __LINE__) sMaterial((unsigned int)-2, 0, 0.0f, 0.0f, 0.0f, 0, tex, 0)))
        {
            s_rankMaterial = 0;
            return false;
        }
        sMaterial *&m = s_rankMaterial;   // re-read through a reference: keeps the global store first
        m->refcount++;
        if (STAB_SEL((tex->width != 256 || tex->height != 128) && WriteMessage, tex->width != 256 || tex->height != 128 && WriteMessage))   // SIM-220: the WriteMessage test covers both sizes
            WriteMessage("Ranks texture dimension must be 256 X 128");
    }
    return true;
}

// Free the shared rank resources.
// FUNCTION: SH3 0x00500ba0
void ReleaseRanks()
{
    delete s_rankMaterial;
    s_rankMaterial = 0;
    delete s_ranksIni;
    s_ranksIni = 0;
}

// The only message: FIGURE_MSG_INDEX asks the figure's index.
// FUNCTION: SH3 0x00500be0
int CCrewFigure::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg != FIGURE_MSG_INDEX)
        return 0;
    return m_index;
}
