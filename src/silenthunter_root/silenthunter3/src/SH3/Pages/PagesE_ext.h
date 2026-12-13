// PagesE_ext.h -- declarations the page TUs of worker E (0x465b30-0x473e20) need from code
// owned elsewhere.  Each block names its owner; move them to the owner's header once it
// exists (requests listed in TU_MAP_465b30-473e20.md).  Image: sh3.exe (header only).
#pragma once

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../Game.h"
#include "../GameShared.h"

// ---- Game.cpp (owner: SH3/Game.cpp).  Game.cpp keeps these file-local today.
void TraceMenuMessage(const char* who, unsigned msg, unsigned p1, unsigned p2);   // 0x402d40
sRuntimeInstance* GetGameObject(unsigned id);                                    // 0x4028a0

// Finds an object of the game's menu tree (inline copy of Game.cpp's helper).
inline sRuntimeInstance* FindGameObject(unsigned id)
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}

// The page 0x62000000 slides its title bar (+0x108) in; inline at each page's ResetAlpha.
#include "PageFore.h"   // CPageFore (0x62000000): m_title, m_scroll
#define SHOW_GAME_TITLE() do {     MenuPage* game = (MenuPage*)FindGameObjectL(0x62000000);     MenuItem** gameTitle = &((CPageFore*)game)->m_title;     (*gameTitle)->MoveTo(MOD_LW(1024.0f), 50.0f, 0, 32.0f, 0);     (*gameTitle)->m_state = 1;     ((CPageFore*)game)->m_scroll = 0;     MenuItem* t = *gameTitle;     float w = (float)(t->m_font->GetTextWidth(t->m_text, 1.0f) - t->m_font->GetTextWidth(t->m_text + 1, 1.0f));     (*gameTitle)->MoveTo(MOD_LW(1024.0f) - w, 50.0f, w, 32.0f, 0.16f); } while (0)

#include "MenuMovie.h"                // CMenuAnimScroll ("Anim Scroll", class id 0x413)

// Career data reached through g_pGame->m_sim->m_gameInfo (Game.cpp declares the same
// objects with other fields; layout from sh3.exe).
// (CCareer in GameShared.h)
inline CCareer* Career()
{
    return (CCareer*)g_pGame->m_sim->m_gameInfo;
}

// ---- other TUs (owners unknown yet): player data
extern char g_PlayerName[];                             // 0x5f5f60
extern int g_PlayerRank;                                // 0x5f5fa4
extern float g_AcademyResults[5];                       // 0x5fd314 (-1.0: not taken)
