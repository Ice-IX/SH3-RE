// PageLayout.h -- CPageLayout, the "Page layout" menu page (id 0x3f000000; PageLayout.cpp): the in-game
// layout (the HUD).  The torpedo and shell pages set its m_pOpenCrewMenu.  sh3.exe.
#pragma once
#include "menucontrols.h"
struct sUnitContact;   // Mission/MisContacts.h
class CLogText;        // Mission/Logging.h

class CPageLayout : public MenuPage {
public:
    CPageLayout(MenuItem* parent, const char* name);
    virtual ~CPageLayout();
    virtual intptr_t Message(int msg, uintptr_t a, uintptr_t b);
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
    void UpdateDials(float dt);
    void UpdateCrewButtons();
    void UpdateCrewGroups(float dt);
    void UpdateCrewBar(CLogText* first, int sel, bool delayed, int lines);
    void UpdateZoomMarks(float dt);

    MenuItem* m_pKeyHighlight;      // +0x108
    MenuItem* m_pOpenHighlight;     // +0x10c
    bool m_bBound;                  // +0x110  SaveScrollOrigin has found the controls (UpdateDials runs only then)
    MenuItem* m_pRudderText;        // +0x114  rudder direction text
    char m_szTimeCompr[8], m_szDepth[8], m_szSpeed[8], m_szRudder[8], m_szHour[8], m_szMinute[8];   // +0x118  "0"
                                    //         dial texts (UpdateDials): time compression, depth, speed (kn), rudder, hour, minute
    MenuItem* m_pCrewBar[3][2];     // +0x148  crew bar parts (two states each)
    int m_nCrewBarState[3];         // +0x160  per crew bar: which of its two parts is shown (toggled by the scroll buttons)
    MenuItem** m_pLayoutButtons;    // +0x16c  [6] the layout buttons 0x3f030001..6
    intptr_t m_focusEntry;          // +0x170
    MenuItem* m_pOpenCrewMenu;      // +0x174  the open crew menu
    int m_openButton, m_lastOpenButton; // +0x178  -1
    MenuItem* m_pCrewScroll[2];     // +0x180  0x3f040004/5 (crew group scroll buttons)
    MenuSlider* m_pCrewSlider;      // +0x188  the crew bar's scroll state
    MenuItem* m_pCrewBarText;       // +0x18c  0x3f040002 the crew bar text
    char m_szCrewBarText[0x400];    // +0x190  its text (UpdateCrewBar)
    float m_fCrewBarDelay;          // +0x590  crew bar refresh delay
    bool m_bCrewBarDirty;           // +0x594  rebuild the crew bar text on the next UpdateCrewGroups
    MenuItem* m_pZoomMarks[5];      // +0x598  zoom marks
    float m_fShade;                 // +0x5ac
    MenuItem* m_pTcLimited;         // +0x5b0  time compression limited
    MenuItem* m_pTcText;            // +0x5b4  0x3f010012 time compression, shown when not limited (text m_szTimeCompr)
    MenuItem* m_pStatusBox;         // +0x5b8  the status box (0x3f220001: its text)
    MenuItem* m_pCrewMenuBox;       // +0x5bc  the crew menu box
    MenuItem* m_pCrewMenuText;      // +0x5c0  0x3f340001 the crew menu prompt (text id m_nCrewMenuTextID + unit category)
    int m_nCrewMenuTextID;          // +0x5c4  its base text id
    sUnitContact* m_nCrewMenuUnit;  // +0x5c8  the unit the crew menu is open for; target of the engage order
    char m_szClock[0x80];           // +0x5cc  "-"; the clock box text: date and local time (UpdateClock)
    unsigned short m_clockMinute;   // +0x64c  minute of the shown clock ('F': none)
    MenuItem* m_pFlashItem;         // +0x650  flashing item
    float m_fFlashTime;             // +0x654  flash time left
    MenuItem* m_pTimeStopped;       // +0x658
};
typedef char size_check_CPageLayout[sizeof(void *) != 4 || sizeof(CPageLayout) == 0x65c ? 1 : -1];
