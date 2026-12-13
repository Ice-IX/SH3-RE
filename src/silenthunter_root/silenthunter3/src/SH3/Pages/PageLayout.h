// PageLayout.h -- CPageLayout, the "Page layout" menu page (id 0x3f000000; PageLayout.cpp): the in-game
// layout (the HUD).  The torpedo and shell pages set its m_174.  sh3.exe.
#pragma once
#include "menucontrols.h"
struct sUnitContact;   // Mission/MisContacts.h
class CLogText;        // Mission/Logging.h

class CPageLayout : public MenuPage {
public:
    CPageLayout(MenuItem* parent, const char* name);
    virtual ~CPageLayout();         // defined after UpdateClock (FITTED: emission order)
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void OnOpen();
    virtual void OnClose();
    bool IsCrewBarShown();
    bool OnScrollButton(unsigned int id);
    void SetStatus(char* text);
    void OnCrewEvent(int what);
    void ShowItem3f120002(bool show);
    void UpdateFlash(float dt);
    unsigned int HitButton(float x, float y);
    bool FitCrewBar(int maxCount);
    void CloseCrewMenu(int cmd);
    bool OpenCrewMenu(sUnitContact* unit);
    bool OnLayoutButton(unsigned int id);
    void ShowHint(int id);
    void UpdateCursor();
    void UpdateClock(bool force);
    void Update47c380(float dt);
    void Update47c670();
    void Update47cad0(float dt);
    void UpdateCrewBar(CLogText* first, int sel, bool delayed, int lines);
    void Update47ce20(float dt);

    MenuItem* m_108;                // +0x108
    MenuItem* m_10c;                // +0x10c
    bool m_110;                     // +0x110
    MenuItem* m_114;                // +0x114  rudder direction text
    char m_118[8], m_120[8], m_128[8], m_130[8], m_138[8], m_140[8];   // +0x118  "0"
    MenuItem* m_148[3][2];          // +0x148  crew bar parts (two states each)
    int m_160[3];                   // +0x160
    MenuItem** m_16c;               // +0x16c  [6] the layout buttons 0x3f030001..6
    int m_170;                      // +0x170
    MenuItem* m_174;                // +0x174  the open crew menu
    int m_178, m_17c;               // +0x178  -1
    MenuItem* m_180[2];             // +0x180  0x3f040004/5 (crew group scroll buttons)
    MenuSlider* m_188;     // +0x188  the crew bar's scroll state
    MenuItem* m_18c;                // +0x18c  0x3f040002
    char m_190[0x400];              // +0x190  its text
    float m_590;                    // +0x590  crew bar refresh delay
    bool m_594;                     // +0x594
    MenuItem* m_598[5];             // +0x598  zoom marks
    float m_5ac;                    // +0x5ac
    MenuItem* m_5b0;                // +0x5b0  time compression limited
    MenuItem* m_5b4;                // +0x5b4
    MenuItem* m_5b8;                // +0x5b8  the status box (0x3f220001: its text)
    MenuItem* m_5bc;                // +0x5bc  the crew menu box
    MenuItem* m_5c0;                // +0x5c0  0x3f340001
    int m_5c4;                      // +0x5c4  its text id
    int m_5c8;                      // +0x5c8
    char m_5cc[0x80];               // +0x5cc  "-"
    unsigned short m_64c;           // +0x64c  minute of the shown clock ('F': none)
    MenuItem* m_650;                // +0x650  flashing item
    float m_654;                    // +0x654  flash time left
    MenuItem* m_658;                // +0x658
};
typedef char size_check_CPageLayout[sizeof(CPageLayout) == 0x65c ? 1 : -1];
