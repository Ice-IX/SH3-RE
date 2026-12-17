// PageSaveInGame.h -- the "Page SaveInGame" menu page (id 0x1a000000): saving the game
// (name edit box and the list of saves).  Names reconstructed.  Image: sh3.exe.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPageSaveInGame : public MenuPage {
public:
    CPageSaveInGame(MenuItem* parent, const char* name);
    virtual ~CPageSaveInGame() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    int ScanDir(const char* dir, const char* ext);  // 0x46f320
    void FillList(const char* ext);         // 0x46f4c0
    void SetupDirs();                       // 0x46f6c0
    void QuitGame();                        // 0x46f8c0
    void FindSave(int* idx);                // 0x46fb70
    void LoadCrew(const char* file);        // 0x46fc00
    int AddName(int askID);                 // 0x46fc60  0: overwrite refused
    int SaveReplay(bool msf);               // 0x46fed0
    int SaveGame(bool msf);                 // 0x46ffa0
    void ShowSaveResult(int ok);            // 0x470070
    void ShowDeleteResult(int ok);          // 0x4700b0
    void SaveCareerGame(const char* crew);  // 0x4700f0

    MenuButton* m_slots[5];         // +0x108  0x1a010001..
    MenuEditBox* m_edit;            // +0x11c  0x1a020008
    MenuButton* m_okButton;         // +0x120  0x1a020009
    MenuListBox* m_list;            // +0x124  0x1a02000a
    MenuItem* m_nameLabel;          // +0x128  0x1a02000c  Name=NameText ("Edit"); looked up only
    MenuItem* m_saveGroup;          // +0x12c  0x1a020000
    char m_saveDir[0x400];          // +0x130
    char m_replayDir[0x400];        // +0x530
    bool m_editingName;             // +0x930  editing the name
    int m_saveMode;                 // +0x934  -1
    char m_name[0x100];             // +0x938
    char m_names[50][0x100];        // +0xa38
};
