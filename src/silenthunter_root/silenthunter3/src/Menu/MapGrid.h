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
    bool m_subGrid, m_unused_25;    // +0x24 draw the 3x3 sub-squares (DrawSubGrid); +0x25 set by the constructor, never read
    char m_prefix[2];               // +0x26 large square letters put in front of sub-square labels (flag 0x40)
    unsigned int m_color;           // +0x28 colour of the lines being drawn
    int m_unused_2c;                // +0x2c  cleared by the constructor, never read
    // The constructor and the destructor are inlines defined in front of g_MapGrid (MapGrid.cpp).
    CMapGrid();
    virtual ~CMapGrid();

    int GetSquareIndex(const char* name);
    void AppendSubSquare(int square, double y);
    void AppendSubAEtoAG(int square, double y);
    void AppendSubAHAJ(int square, double y);
    void AppendSubAKAM(int square, double y);
    void AppendSubCG(int square, double y);
    void AppendSubCK(int square, double y);
    void AppendSubCO(int square, double y);
    void AppendSubCN(int square, double y);
    void AppendSubBF(int square, double y);
    void AppendSubAD(int square, double y);
    void AppendSubAL(int square, double y);
    void AppendSubAN(int square, double y);
    void AppendSubAO(int square, double y);
    void AppendSubBG(int square, double y);
    void AppendSubBH(int square, double y);
    void AppendSubCF(int square, double y);
    void AppendSubCH(int square, double y);
    void AppendSubCJ(int square, double y);
    void DrawSubGrid(int nx, int stepX, int cntX, int ny, int stepY, int cntY, float x0, float y0,
                     float x1, float y1, int padL, int padR, int padT, int padB);
    void DrawSquare(float x0, float y0, float x1, float y1);
    void DrawRow(int row, int n, float y0, float y1, float xmin, float xmax);
    void DrawRowNames(int row, float a, float b);
    void DrawSubLabels9(float x, float y, float w);
    void DrawSubLabels9x3(float x, float y, float w);
    void DrawSubLabels9x6(float x, float y, float w);
    void DrawSubLabels6x5(float x, float y, float w);
    void DrawSubLabels9x7(float x, float y, float w);
    void DrawSubLabelsBlock3(float x, float y, float w, int a, int nx, int ny);
    void DrawSubLabelsBlock4(float x, float y, float w, int a, int nx, int ny);
    void DrawSubLabelsBlock2(float x, float y, float w, int a, int nx, int ny);
    void DrawSubLabelsBlock5(float x, float y, float w, int a, int nx, int ny);
    void DrawSubLabelsBlockRight2(float x, float y, float w, int a);
    void DrawLabelsAD();
    void DrawLabelsAM();
    void DrawLabelsAN();
    void DrawLabelsAO();
    void DrawLabelsBF();
    void DrawRow9(double xmin, double xmax);
    void DrawGrid(double x0, double y0, double x1, double y1);
    void DrawNames(double x0, double y0, double x1, double y1);
    void Draw(sCamera* cam, float x0, float y0, float x1, float y1, float offX, float offY,
              float scaleX, float scaleY, int flags, FILE* fp);
    void DrawRow10(double xmin, double xmax);
    void DrawRegionAKtoAO(double xmin, double xmax);
    void DrawRegionAEtoAG(double xmin, double xmax);
    void DrawSquareCF();
    void DrawSquareBH();
    void DrawSquareCH();
    void DrawSquareCJ();
    void DrawSquareCK();
    void DrawSquareCN();
    void DrawSquareCO();
    void DrawSquareAH();
    void DrawSquareAJ();
    void DrawSquareAD();
    void DrawSquareBF();
    void DrawSquareBG();
    void DrawSquareAK();
    void DrawSquareAL();
    void DrawSquareAM();
    void DrawSquareAN();
    void DrawSquareAO();
    void DrawSquareAE();
    void DrawSquareAF();
    void DrawSquareAG();
    void DrawSquareLabels(int row, int col);
    char* GetName(double x, double y);
    void AppendIrregularSquareBC(int square, double y);
    void AppendIrregularSquareA(int square, double y);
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
