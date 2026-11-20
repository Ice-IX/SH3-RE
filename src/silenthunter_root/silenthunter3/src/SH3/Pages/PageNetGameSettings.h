// PageNetGameSettings.h -- "Page net game settings" (id 0x58000000): the multiplayer
// mission list (the folders of Data/MultiMissions/<language>/) and the briefing of the
// selected mission.  Part of sh3.exe.  Reached from Page net session settings when the session
// type is "mission from a list"; its OK button copies the mission to the shared map file and
// creates the session (StartNetGame).
#pragma once
#include "menucontrols.h"

class CPageNetGameSettings : public MenuPage {
public:
    void ScanDir(MenuListBox* list);
    CPageNetGameSettings(MenuItem* parent, const char* name);
    virtual ~CPageNetGameSettings() {} virtual void Action(float dt);   // == CPageFore::Action (ICF, 0x476980): vftable slot 9
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void UpdateMission();

    MenuListBox* m_list;        // +0x108  0x58000007 the mission folders
    char m_briefing[10000];     // +0x10c  briefing of the selected mission (text 0x58000006)
    char m_players[0x100];      // +0x281c  "<label> <n>" human player slots (text 0x58000004)
    int m_humanPlayers;         // +0x291c  human player slots of the selected mission
    char m_dir[0x104];          // +0x2920  Data/MultiMissions/<language>/
};
