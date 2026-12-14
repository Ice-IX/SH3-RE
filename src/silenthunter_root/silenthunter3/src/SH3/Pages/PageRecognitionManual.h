// PageRecognitionManual.h -- "Page recognition manual" (PageRecognitionManual.cpp), used by the periscope page
// (Menu/PeriscopePage.cpp: ShowContact).  Needs menucontrols.h (MenuPage) first.
#ifndef SH3_PAGES_PAGERECOGNITIONMANUAL_H
#define SH3_PAGES_PAGERECOGNITIONMANUAL_H

class CIniFile;
struct sCamera;
class CPlatform;
struct sUnitContact;
class CCountry;
class CZonesProps;

class CPageRecognitionManual : public MenuPage {
public:
    CPageRecognitionManual(MenuItem* parent, const char* name);
    virtual ~CPageRecognitionManual();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    bool IsTargetShown();
    void LayoutCompartments(CIniFile* ini);     // 0x4795f0
    bool LoadClasses();             // 0x4798d0
    void UpdateSelection();         // 0x479820
    void DrawScale(sCamera* cam, float x, float y, float w, float h, int n, int step);    // 0x479bc0
    bool ShowClass(CPlatform* desc);            // 0x479eb0
    bool StepClass(int dir);                    // 0x47a7e0
    void ShowContact(sUnitContact* c);  // 0x47a880 (name invented; called by Menu/PeriscopePage.cpp)

    int m_nSides;                   // +0x108  number of sides
    int m_curSide;                  // +0x10c  current side (m_nSides: merchants)
    CCountry** m_classes;           // +0x110  (EngAlloc'ed)
    CPlatform* m_shown;             // +0x114  class shown
    int m_shownIdx;                 // +0x118  its index in the current list
    int m_pageSize;                 // +0x11c  6  (despite the name: segments of the length scale)
    int m_metresPerSegment;         // +0x120  0x32  metres per scale segment
    float m_silX, m_silY, m_silW, m_silH; // +0x124  silhouette box (x, y, w, h)
    MenuItem* m_134;                // +0x134  0x25050000
    MenuItem* m_138;                // +0x138  0x25040006
    MenuItem* m_13c;                // +0x13c  0x25020000
    MenuItem* m_140;                // +0x140  0x25020001
    MenuItem* m_144;                // +0x144  0x25060003
    CZonesProps* m_pZonesProps; char m_data[6][16]; // +0x148 the compartment names; +0x14c "0"
    bool m_1ac;                     // +0x1ac
};

#endif
