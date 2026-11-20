// PageAudioSettings.h -- the "Page audio settings" menu page (0x453b60-0x4543d0): four
// volume knobs and the music check box (sh3.exe).  Knob k sets sound channel 0xff, 0, 4, 3
// (k = 0..3) of the sound system (message 10 = set, 11 = get, 12 = stop the test sounds?);
// which channel is which group of sounds is not established here.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

// A rotary knob: the angle it shows.
struct MenuKnob : MenuItem {
    char _pad_c8[0x128 - sizeof(MenuItem)];
    float m_angle;                      // +0x128
};

class CPageAudioSettings : public MenuPage {
public:
    CPageAudioSettings(MenuItem* parent, const char* name);
    virtual ~CPageAudioSettings() {} virtual void Draw(void* cam);   // == CPageTDC::Draw (0x47fab0) (ICF)
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void SetVolume(sVirtual* sound, int which, int volume);

    MenuItem* m_backButton;         // +0x108  0x6d00001c
    MenuItem* m_backHighlight;      // +0x10c  0x6d00001d
    MenuItem* m_apply;              // +0x110  0x6d000010
    float m_angle[4];               // +0x114
    MenuCheckBox* m_music;          // +0x124  0x6d000022
    bool m_musicOn;                 // +0x128
    MenuKnob* m_knobs[4];           // +0x12c  0x6d010001, 0x6d020001, ...
    char m_volText[4][8];           // +0x13c
};
