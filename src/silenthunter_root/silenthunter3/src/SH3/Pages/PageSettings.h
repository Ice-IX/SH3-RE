// PageSettings.h -- the "Page settings" menu page (language settings, 0x4532d0-0x453b60).
// sh3.exe.  Three language lists, one entry per language of data/cfg/Localization.cfg
// ([NbLang] Nb): language 0 = menu texts, 1 = voices, 2 = keyboard layout (main.cfg
// [SETTINGS] TextsLanguage / VoicesLanguage / KeybLanguage; the third list's member name
// m_subLang is a reconstruction).  The page also leads to the audio and video settings.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPageSettings : public MenuPage {
public:
    CPageSettings(MenuItem* parent, const char* name);
    virtual ~CPageSettings() {}
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();

    MenuItem* m_title;              // +0x108  0x6c000003
    MenuItem* m_subtitle;           // +0x10c  0x6c000004
    char m_titleText[0x100];        // +0x110
    int m_unused_210;               // +0x210  set to 0 by the ctor, never read
    MenuItem* m_logo;               // +0x214  0x6c000023
    MenuItem* m_backButton;         // +0x218  0x6c00001c
    MenuItem* m_backHighlight;      // +0x21c  0x6c00001d
    MenuListBox* m_textLang;        // +0x220  0x6c000005
    MenuListBox* m_voiceLang;       // +0x224  0x6c000008
    MenuListBox* m_subLang;         // +0x228  0x6c00000c
    MenuItem* m_soundButton;        // +0x22c  0x6c000024  "Sound settings" (Name=Sound config)
    MenuItem* m_videoButton;        // +0x230  0x6c00000a  "Video settings" (Name=Video config)
    int m_unused_234;  // +0x234  nothing reads or writes it (all modules; the class functions)
    int m_lang[3];                  // +0x238  selections (GetLanguage(0..2))
};
