// MapGrid.h -- the map grid (naval grid squares: names, lines and labels of the navigation map).
// Code in MapGrid.cpp (0x497.. - 0x4a0e60); g_pMapGrid 0x53cfa8 -> g_MapGrid 0x53cfe8.
#ifndef MENU_MAPGRID_H
#define MENU_MAPGRID_H
#include <stdio.h>
#include "../Kernel/Kernel.h"

class CMapGrid {
public:
    char m_name[16];                // +0x04 last square name
    unsigned int m_colors[4];       // +0x14 line colour per grid level (0 = level not drawn)
    bool m_24, m_25;                // +0x24
    char m_prefix[2];               // +0x26 large square letters put in front of sub-square labels (flag 0x40)
    unsigned int m_color;           // +0x28 colour of the lines being drawn
    int m_2c;                       // +0x2c
    // The constructor and the destructor are inlines defined in front of g_MapGrid (destructor first): the first
    // user of the vftable is then compiled there and ??_G stands at 0x49ca60, between DrawLabels_49c9c0 and
    // AppendSub_49ca80, as in sh3.exe (in-class bodies put ??_G in front of the object's first function).
    CMapGrid();
    virtual ~CMapGrid();

    int GetSquareIndex(const char* name);
    void AppendSubSquare(int square, double y);
    void AppendSub_497e60(int square, double y);
    void AppendSub_497fa0(int square, double y);
    void AppendSub_498120(int square, double y);
    void AppendSub_49a030(int square, double y);
    void AppendSub_49a1b0(int square, double y);
    void AppendSub_49a330(int square, double y);
    void AppendSub_49af50(int square, double y);
    void AppendSub_498ff0(int square, double y);
    void AppendSub_4979d0(int square, double y);
    void AppendSub_4982e0(int square, double y);
    void AppendSub_498670(int square, double y);
    void AppendSub_498c10(int square, double y);
    void AppendSub_499280(int square, double y);
    void AppendSub_499640(int square, double y);
    void AppendSub_499b80(int square, double y);
    void AppendSub_49a4b0(int square, double y);
    void AppendSub_49aa00(int square, double y);
    void DrawSubGrid(int nx, int stepX, int cntX, int ny, int stepY, int cntY, float x0, float y0,
                     float x1, float y1, int padL, int padR, int padT, int padB);
    void DrawSquare(float x0, float y0, float x1, float y1);
    void DrawRow(int row, int n, float y0, float y1, float xmin, float xmax);
    void DrawRowNames(int row, float a, float b);
    void DrawSubLabels9(float x, float y, float w);
    void DrawLabels_49bc00(float x, float y, float w);
    void DrawLabels_49bcb0(float x, float y, float w);
    void DrawLabels_49bd80(float x, float y, float w);
    void DrawLabels_49be60(float x, float y, float w);
    void DrawLabels_49bf30(float x, float y, float w, int a, int nx, int ny);
    void DrawLabels_49c1b0(float x, float y, float w, int a, int nx, int ny);
    void DrawLabels_49bff0(float x, float y, float w, int a, int nx, int ny);
    void DrawLabels_49c0d0(float x, float y, float w, int a, int nx, int ny);
    void DrawLabels_49c9c0(float x, float y, float w, int a);
    void DrawLabels_49c270();
    void DrawLabels_49c3d0();
    void DrawLabels_49c530();
    void DrawLabels_49c650();
    void DrawLabels_49c810();
    void DrawRow9(double xmin, double xmax);
    void DrawGrid(double x0, double y0, double x1, double y1);
    void DrawNames(double x0, double y0, double x1, double y1);
    void Draw(sCamera* cam, float x0, float y0, float x1, float y1, float offX, float offY,
              float scaleX, float scaleY, int flags, FILE* fp);
    void DrawRow10(double xmin, double xmax);
    void DrawRegion_4a0820(double xmin, double xmax);
    void DrawRegion_4a0900(double xmin, double xmax);
    void DrawPart_49d200();
    void DrawPart_49b5f0();
    void DrawPart_49d320();
    void DrawPart_49d570();
    void DrawPart_49d7c0();
    void DrawPart_49d8e0();
    void DrawPart_49dab0();
    void DrawPart_49e020();
    void DrawPart_49e1f0();
    void DrawPart_49f340();
    void DrawPart_49dbd0();
    void DrawPart_49b110();
    void DrawPart_49e3c0();
    void DrawPart_49e590();
    void DrawPart_49e790();
    void DrawPart_49eac0();
    void DrawPart_49eec0();
    void DrawPart_49f5c0();
    void DrawPart_49f6e0();
    void DrawPart_49f800();
    void DrawSquareLabels(int row, int col);
    char* GetName(double x, double y);
    void AppendSub_49ca80(int square, double y);
    void AppendSub_49cd30(int square, double y);
    void DrawRow0(double xmin, double xmax);
    void DrawRow1(double xmin, double xmax);
    void DrawRow2(double xmin, double xmax);
    void DrawRow3(double xmin, double xmax);
    void DrawRow4(double xmin, double xmax);
    void DrawRow5(double xmin, double xmax);
    void DrawRow6(double xmin, double xmax);
    void DrawRow7(double xmin, double xmax);
    void DrawRow8(double xmin, double xmax);
};

extern CMapGrid* g_pMapGrid;        // 0x53cfa8

#endif
