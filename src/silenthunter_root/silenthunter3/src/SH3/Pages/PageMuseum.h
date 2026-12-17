// PageMuseum.h -- the "Page Museum" menu page (id 0x0c000000): the unit museum (sides,
// unit categories, classes, the 3D view and the description).  Names reconstructed.
// Image: sh3.exe.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CCountry;
struct CSubTargeting;

class CPageMuseum : public MenuPage {
public:
    CPageMuseum(MenuItem* parent, const char* name);
    virtual ~CPageMuseum();
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    int GetCategory(int index);
    void LoadSides();
    void FillCategories();
    void LoadDescription();
    void FillClasses();
    void SelectClass();
    void ShowUnit();
    void Setup3DView();
    void FillYears();
    void UpdateCursor();

    MenuItem* m_backButton;         // +0x108  0xc00001c
    MenuItem* m_backHighlight;      // +0x10c  0xc00001d
    MenuItem* m_pageName;           // +0x110  0xc000008  "MUSEUM"; looked up only
    MenuListBox* m_categories;      // +0x114  0xc000001
    MenuListBox* m_classes;         // +0x118  0xc00000a
    MenuListBox* m_yearList;        // +0x11c  0xc000003
    MenuListBox* m_sideList;        // +0x120  0xc000006
    MenuItem* m_descText;           // +0x124  0xc000021
    CCountry** m_sides;          // +0x128
    int m_curSide;                  // +0x12c
    int m_nSides;                   // +0x130
    int m_category;                 // +0x134  side unit list: 0 types 0..13 / 100..104, 1 types 200..203, 2 types 300..306
    int m_unit;                     // +0x138
    char m_yearText[7][6];          // +0x13c  1939..1945
    char _pad_166[0x178 - 0x166];
    bool m_subs;                    // +0x178  in list 0: true shows types 0..13, false types 100..104 (name kept from an earlier reading)
    char m_desc[0x617c - 0x179];    // +0x179
    CSubTargeting* m_scene;               // +0x617c  (Mission/MisTargeting.cpp, as CGame::m_targeting)
};
