// PageMessage.h -- "Page message" (id 0x10000000): the modal message box with up to four
// buttons.  Game.cpp holds the instance in g_pExitPrompt_r3 (0x54499c).  sh3.exe.
// (A MenuGroup, not a MenuPage: it is drawn over whatever page is open.)
#pragma once
#include "menucontrols.h"

class CPageMessage : public MenuGroup {
public:
    CPageMessage(MenuItem* parent, const char* name);
    virtual ~CPageMessage() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    // Shows the box and runs it modally until a button (or Escape) closes it.
    void Run(int numButtons, char* title, char* text, int* result, char** labels);
    void ShowOK(char* title, char* text);
    int Ask(char* title, char* text, int def);    // 0: yes, 1: no

    MenuStaticText* m_title;    // +0xec   0x10000001
    int m_unused_f0;            // +0xf0  nothing reads or writes it (all modules; the class functions)
    MenuStaticText* m_text;     // +0xf4   0x64
    MenuButton* m_buttons[4];   // +0xf8   7..10
    MenuStaticBmp* m_back;      // +0x108  0x10000002
    int* m_result;              // +0x10c  index of the pressed button
    int m_numButtons;           // +0x110
    bool m_done;                // +0x114
    bool m_running;             // +0x115
    float m_unused_118;         // +0x118  set to -10.0f by both ctors, never read
    int m_unused_11c;           // +0x11c  set to 0x100 by both ctors, never read
    int m_unused_120;           // +0x120  set to 0x80 by both ctors, never read
    bool m_escape;              // +0x124  Escape is down
    MenuItem* m_prevFocus;      // +0x128
    int m_unused_12c;           // +0x12c  set to 0 by both ctors, never read
    // SH3B-41 (not in sh3.exe): the labels of the box being shown, to show it again after a nested box
    char** m_stabLabels;        // +0x130
private:
    void Layout(int numButtons, char* title, char* text, char** labels);   // Run's first part (SH3B-41)
};
