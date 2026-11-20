// GunSight.h -- the gun crosshair/ammo selector embedded in the gun pages (deck gun, 37mm,
// 20mm).  Implemented in another library (code 0x4aed40-0x4af1ff); declared here for worker
// F's page TUs.  Names are reconstructed.  (sh3.exe.)  The ammunition buttons are a row of
// m_count controls starting at the page's id + 1; Select(gun, i) loads ammunition i on the
// player's manned gun (i = -1: just shows the gun's current ammunition).
#pragma once

#include "menucontrols.h"

class CGunSight {
public:
    int m_count;                    // +0x00  4
    MenuItem** m_items;             // +0x04  the ammo buttons
    float m_x, m_y;                 // +0x08
    float m_size;                   // +0x10  64
    float m_gap;                    // +0x14  8

    CGunSight();                                            // 0x4aeeb0
    ~CGunSight();                                           // 0x4aef00
    static void* GetGun();                                  // 0x4aed40  the player's gun (or NULL)
    void Init(unsigned int firstID);                        // 0x4aed60
    bool Select(void* gun, int ammo);                       // 0x4aee10  -1: the gun's current one
    void Draw(void* cam, void* gun);                        // 0x4aef20
};
