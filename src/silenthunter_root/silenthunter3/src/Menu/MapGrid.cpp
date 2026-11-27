// MapGrid.cpp -- sh3.exe 0x497370-0x4a107f (TU boundaries: Menu/TU_MAP.md).
// The Kriegsmarine naval grid ("AN 1234") of the navigation map: square names and the
// drawing of the grid either on the screen (sCamera) or into a bitmap file.
// Image: sh3.exe.  All functions have complete bodies (MenuStub.h is still included, unused).
//
// How it works: the grid is not computed from a formula but hard-coded, as in the original -- the
// large squares (two letters, table g_gridNames, 14 per row) lie in bands of rows; each band has its
// own row height (g_gridRowStep, 0.9 .. 2.25 map units) and every large square is split 3 x 3 into
// 9 sub-squares numbered by the g_sub* tables (and further for the digits of the full name).  Odd
// coastal areas are handled by the many DrawRow* / DrawPart_* / AppendSub_* functions, each covering
// one region with its own constants.  All output goes through the function pointers g_pGridMoveTo /
// g_pGridLineTo / g_pGridText / g_pGridLabel, so the same code draws on the screen (sCamera 2D lines
// and text) or into an 8-bit bitmap file (BmpMoveTo / BmpLineTo write pixels with fseek / fwrite).
// Coordinates are the map's degrees (map metres / 120 000, see NavMap's DrawCoarseGrid): the grid
// spans y = -38.1 .. 67, and GetName works on -x (-36.45 .. 101); the pixel position is
// coord * g_gridScale + g_gridOff.  Row heights such as 0.9 are therefore in degrees.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "../Kernel/Kernel.h"
#include "MenuStub.h"
#ifdef CP_ENABLED                           // community-patch options (docs/community-patches/PLAN.md, WP2)
#include "../CommunityPatches/CPTycho.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_TYCHO(field, vanilla)            vanilla
#define CP_TYCHO_GRID_COLORS(colors)
#endif
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../Stability/Stability.h"
#else                                       // the byte-identical build: the original tokens (no include: it takes a $L number)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 24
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

// ---- globals (kept extern for now; this TU's .bss 0x5543bc-0x5543db and .data)
extern FILE* g_pGridFile;           // 0x5543bc  bitmap being written
extern sCamera* g_pGridCam;         // 0x5543c0
extern float g_gridOffX;            // 0x5543c4
extern float g_gridOffY;            // 0x5543c8
extern int g_gridBmpW;              // 0x5543cc
extern int g_gridBmpH;              // 0x5543d0
extern int g_gridPenX;              // 0x5543d4
extern int g_gridPenY;              // 0x5543d8
float g_gridScaleX = 10.0f;         // 0x53cd28 (.data of this TU from here on: sh3.exe 0x53cd28-0x53d06f, definition order)
float g_gridScaleY = 10.0f;         // 0x53cd2c
void CamMoveTo(float x, float y, unsigned int color); void (*g_pGridMoveTo)(float x, float y, unsigned int color) = CamMoveTo;    // 0x53cd30
void CamLineTo(float x, float y, unsigned int color); void (*g_pGridLineTo)(float x, float y, unsigned int color) = CamLineTo;    // 0x53cd34
extern CMapGrid* g_pMapGrid;        // 0x53cfa8 (defined after the name table)
void NoGridText(char* text, float x, float y); void (*g_pGridText)(char* text, float x, float y) = NoGridText;     // 0x53cd38
void (*g_pGridLabel)(char* text, float x, float y) = NoGridText;    // 0x53cd3c
extern const int g_gridRowCount[];  // 0x528708
char* g_gridNames[154] = { "GK ", "GL ", "GM ", "GN ", "GO ", "GP ", "GQ ", "GR ", "", "", "", "", "", "", "GA ", "GB ", "GC ", "GD ", "GE ", "GF ", "GG ", "GH ", "GJ ", "", "", "", "", "", "FQ ", "FR ", "FS ", "FT ", "FU ", "FV ", "FW ", "", "", "", "", "", "", "", "FJ ", "FK ", "FL ", "FM ", "FN ", "FO ", "FP ", "", "", "", "", "", "", "", "FA ", "FB ", "FC ", "FD ", "FE ", "FF ", "FG ", "FH ", "", "", "", "", "", "", "PB ", "PC ", "EL ", "EM ", "EN ", "EO ", "EP ", "EQ ", "ER ", "ES ", "ET ", "EU ", "EV ", "EW ", "PA ", "EA ", "EB ", "EC ", "ED ", "EE ", "EF ", "EG ", "EH ", "EJ ", "EK ", "", "", "", "DK ", "DL ", "DM ", "DN ", "DO ", "DP ", "DQ ", "DR ", "DS ", "DT ", "DU ", "", "", "", "DA ", "DB ", "DC ", "DD ", "DE ", "DF ", "DG ", "DH ", "DJ ", "", "", "", "", "", "CA ", "CB ", "CC ", "CD ", "CE ", "CF ", "CG ", "", "", "", "", "", "", "", "BA ", "BB ", "BC ", "BD ", "BE ", "", "", "", "", "", "", "", "", "" };   // 0x53cd40-0x53cfa7: square names, 14 per row (bytes of sh3.exe; the "" entries are empty columns)
extern double g_gridRowTop[];       // 0x53d018 (after g_MapGrid in sh3.exe: a dynamic initializer cl folded into .data, like g_MapGrid's; defined in front of g_MapGrid below, from the file static g_grid53cfb0)
extern const double g_gridRowStep[]; extern const double g_gridLatMin;    // 0x528698, 0x528700
extern const int g_sub0[10];       // 0x528878
extern const int g_sub1[10];       // 0x528850
extern const int g_sub2[10];       // 0x528828
extern const int g_sub3[10];       // 0x528800
extern const int g_sub4[10];       // 0x5287d8
extern const int g_sub5[10];       // 0x5287b0
extern const int g_sub6[10];       // 0x528788
extern const int g_sub7[10];       // 0x528760
extern const int g_sub8[10];       // 0x528738
extern const int g_t5288a0[];
extern const int g_t5288bc[];
extern const int g_t5288d8[];
extern const int g_t5288f4[];
extern const int g_t528910[];

// Text output that draws nothing (ICF-folded with the other empty functions at 0x4c4d80).
void NoGridText(char* text, float x, float y)
{
}

// Line to a grid point (map units) through the current pen (inlined everywhere).
inline void GridLineTo(float x, float y)
{
    g_pGridLineTo(x * g_gridScaleX + g_gridOffX, y * g_gridScaleY + g_gridOffY, g_pMapGrid->m_color);
}

// FUNCTION: SH3 0x00497370
void CamMoveTo(float x, float y, unsigned int color)
{
    g_pGridCam->MoveTo2D(x, y, color);
}

// FUNCTION: SH3 0x00497390
void CamLineTo(float x, float y, unsigned int color)
{
    g_pGridCam->LineTo2D(x, y, color);
}

// Bitmap output (Draw with a FILE*): the pen is in pixels; lines must be horizontal or vertical and
// are written as bytes of colour `color' (low byte) into the open bitmap, bottom-up rows.
// FUNCTION: SH3 0x004973b0
void BmpMoveTo(float x, float y, unsigned int color)
{
    g_gridPenX = (int)(x + 0.5f);
    g_gridPenY = (int)(y + 0.5f);
}

// FUNCTION: SH3 0x004973e0
void BmpLineTo(float fx, float fy, unsigned int color)
{
    if (!color)
        return;
    char c = (char)color;
    int x = (int)(fx + 0.5f);
    int y = (int)(fy + 0.5f);
    if (g_gridPenX < 0 || g_gridPenY < 0 || x < 0 || y < 0) {
        OutputDebugStringA("Negative value!\n");
        return;
    }
    if (g_gridPenX != x && g_gridPenY != y) {
        char buf[256];
        sprintf(buf, "Not a horizontal or vertical line! DX=%.1f DY=%.1f\n", x - g_gridPenX, y - g_gridPenY);
        OutputDebugStringA(buf);
    }
    if (g_gridPenX == x) {
        int y0 = g_gridBmpH - __max(y, g_gridPenY) - 1;
        int y1 = g_gridBmpH - __min(y, g_gridPenY) - 1;
        fseek(g_pGridFile, g_gridBmpW * y0 + x, SEEK_SET);
        for (int i = y0; i <= y1; i++) {
            fwrite(&c, 1, 1, g_pGridFile);
            fseek(g_pGridFile, g_gridBmpW - 1, SEEK_CUR);
        }
    } else if (g_gridPenY == y) {
        int x0 = __min(x, g_gridPenX);
        int x1 = __max(x, g_gridPenX);
        fseek(g_pGridFile, (g_gridBmpH - y - 1) * g_gridBmpW + x0, SEEK_SET);
        for (int i = x0; i <= x1; i++)
            fwrite(&c, 1, 1, g_pGridFile);
    }
    g_gridPenX = x;
    g_gridPenY = y;
}

// FUNCTION: SH3 0x004975a0
void DrawGridLine(float x0, float y0, float x1, float y1)
{
    g_pGridMoveTo(x0 * g_gridScaleX + g_gridOffX, y0 * g_gridScaleY + g_gridOffY, g_pMapGrid->m_color);
    g_pGridLineTo(x1 * g_gridScaleX + g_gridOffX, y1 * g_gridScaleY + g_gridOffY, g_pMapGrid->m_color);
}

// The three text outputs: large square names (dark), sub-square numbers (grey), sub-square numbers
// with the large square's letters in front.
// FUNCTION: SH3 0x00497620
void DrawGridLabel(char* text, float x, float y)
{
    g_pGridCam->WriteText((int)(x * g_gridScaleX + g_gridOffX - 5.0f), (int)(y * g_gridScaleY + g_gridOffY) - 8, -1,
                          text, CP_TYCHO(gridLabelColors[0], 0x111111ff), -1);
}

// FUNCTION: SH3 0x00497670
void DrawGridLabel2(char* text, float x, float y)
{
    g_pGridCam->WriteText((int)(x * g_gridScaleX + g_gridOffX - 5.0f), (int)(y * g_gridScaleY + g_gridOffY), -1,
                          text, CP_TYCHO(gridLabelColors[1], 0x333333aa), -1);
}

// FUNCTION: SH3 0x004976c0
void DrawSquareLabel(char* text, float x, float y)
{
    char buf[32] = { g_pMapGrid->m_prefix[0], g_pMapGrid->m_prefix[1], 0 };
    strcat(buf, text);
    g_pGridCam->WriteText((int)(x * g_gridScaleX + g_gridOffX - 10.0f), (int)(y * g_gridScaleY + g_gridOffY), -1,
                          buf, CP_TYCHO(gridLabelColors[2], 0x333333aa), -1);
}

// Index of a two-letter large square ("AN", "BE", ...; the letter I is skipped) in the grid's own
// numbering; 0 for names that do not exist.
// FUNCTION: SH3 0x00497780
int CMapGrid::GetSquareIndex(const char* name)
{
    int n = name[1] - 'A';
    if (name[1] > 'I')
        n--;
    switch (name[0]) {
    case 'A':
        if (name[1] >= 'D' && name[1] <= 'O')
            return n - 2;
        break;
    case 'B':
        if (name[1] >= 'A' && name[1] <= 'H')
            return n + 12;
        break;
    case 'C':
        if (name[1] >= 'A' && name[1] <= 'O') {
            if (name[1] <= 'K')
                return n + 20;
            return n + 18;
        }
        break;
    case 'D':
        if (name[1] >= 'A' && name[1] <= 'U')
            return n + 32;
        break;
    case 'E':
        if (name[1] >= 'A' && name[1] <= 'W')
            return n + 52;
        break;
    case 'F':
        if (name[1] >= 'A' && name[1] <= 'W')
            return n + 74;
        break;
    case 'G':
        if (name[1] >= 'A' && name[1] <= 'R')
            return n + 96;
        break;
    case 'P':
        if (name[1] >= 'A' && name[1] <= 'C')
            return n + 113;
        break;
    }
    return 0;
}

// Regular area: `square' = row band index (from the south, 0.9 units each), y = the other coordinate.
// Sets m_name to the large square's letters plus the 2-digit sub-square number (g_sub* by column
// within the square, row within the band); nothing if the point is outside the band.
// FUNCTION: SH3 0x00497890
void CMapGrid::AppendSubSquare(int square, double y)
{
    char buf[8];
    int row = square / 9;
    if (y > g_gridRowTop[row])
        return;
    int n = (int)((g_gridRowTop[row] - y) / g_gridRowStep[row]);
    if (n / 9 > 13)
        return;
    strcpy(m_name, g_gridNames[row * 14 + n / 9]);
    int v = 0;
    switch (square % 9) {
    case 0: v = g_sub0[n % 9]; break;
    case 1: v = g_sub1[n % 9]; break;
    case 2: v = g_sub2[n % 9]; break;
    case 3: v = g_sub3[n % 9]; break;
    case 4: v = g_sub4[n % 9]; break;
    case 5: v = g_sub5[n % 9]; break;
    case 6: v = g_sub6[n % 9]; break;
    case 7: v = g_sub7[n % 9]; break;
    case 8: v = g_sub8[n % 9]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// The AppendSub_* functions below are the special cases of AppendSubSquare for irregular squares:
// each maps a position to a sub-square number through its own small tables (first entry = count).
// FUNCTION: SH3 0x004979d0
//   (the tables lie in the frame in name order, so the names follow their addresses)
void CMapGrid::AppendSub_4979d0(int square, double y)
{
    char buf[8];
    int t0[5] = { 5, 0x5f, 0x60, 0x61, 0x62 };
    int t1[5] = { 5, 0x5b, 0x5c, 0x5d, 0x5e };
    int t3[10] = { 9, 0x43, 0x44, 0x45, 0x4d, 0x4e, 0x4f, 0x57, 0x58, 0x59 };
    int t6[10] = { 9, 0x40, 0x41, 0x42, 0x4a, 0x4b, 0x4c, 0x54, 0x55, 0x56 };
    int t4[10] = { 9, 0x3d, 0x3e, 0x3f, 0x47, 0x48, 0x49, 0x51, 0x52, 0x53 };
    int t5[10] = { 9, 0x25, 0x26, 0x27, 0x2f, 0x30, 0x31, 0x39, 0x3a, 0x3b };
    int t7[10] = { 9, 0x22, 0x23, 0x24, 0x2c, 0x2d, 0x2e, 0x36, 0x37, 0x38 };
    int t8[10] = { 9, 0x1f, 0x20, 0x21, 0x29, 0x2a, 0x2b, 0x33, 0x34, 0x35 };
    int t2[7] = { 6, 0x11, 0x12, 0x13, 0x1b, 0x1c, 0x1d };
    int v = 0;
    switch (square) {
    case 0x3f: v = (t0 + 1)[-(int)(y / -1.8f)]; break;
    case 0x40: v = (t1 + 1)[-(int)(y / -1.8f)]; break;
    case 0x41: v = (t3 + 1)[-(int)(y / -2.25f)]; break;
    case 0x42: v = (t6 + 1)[-(int)(y / -2.25f)]; break;
    case 0x43: v = (t4 + 1)[-(int)(y / -2.25f)]; break;
    case 0x44: v = (t5 + 1)[-(int)(y / -2.25f)]; break;
    case 0x45: v = (t7 + 1)[-(int)(y / -2.25f)]; break;
    case 0x46: v = (t8 + 1)[-(int)(y / -2.25f)]; break;
    case 0x47: v = (t2 + 1)[-(int)(y / -2.25f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x00497e60
void CMapGrid::AppendSub_497e60(int square, double y)
{
    char buf[8];
    int v = 0;
    switch (square) {
    case 0x41: v = g_sub0[-(int)(y / -2.25f)]; break;
    case 0x42: v = g_sub1[-(int)(y / -2.25f)]; break;
    case 0x43: v = g_sub2[-(int)(y / -2.25f)]; break;
    case 0x44: v = g_sub3[-(int)(y / -2.25f)]; break;
    case 0x45: v = g_sub4[-(int)(y / -2.25f)]; break;
    case 0x46: v = g_sub5[-(int)(y / -2.25f)]; break;
    case 0x47: v = g_sub6[-(int)(y / -2.25f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x00497fa0
void CMapGrid::AppendSub_497fa0(int square, double y)
{
    char buf[8];
    int v = 0;
    switch (square) {
    case 0x36: v = g_sub0[-(int)(y / -1.5f)]; break;
    case 0x37: v = g_sub1[-(int)(y / -1.5f)]; break;
    case 0x38: v = g_sub2[-(int)(y / -1.5f)]; break;
    case 0x39: v = g_sub3[-(int)(y / -1.5f)]; break;
    case 0x3a: v = g_sub4[-(int)(y / -1.5f)]; break;
    case 0x3b: v = g_sub5[-(int)(y / -1.5f)]; break;
    case 0x3c: v = g_sub6[-(int)(y / -1.8f)]; break;
    case 0x3d: v = g_sub7[-(int)(y / -1.8f)]; break;
    case 0x3e: v = g_sub8[-(int)(y / -1.8f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x00498120
void CMapGrid::AppendSub_498120(int square, double y)
{
    char buf[8];
    int v = 0;
    switch (square) {
    case 0x36: v = g_sub0[-(int)(y / -1.5f)]; break;
    case 0x37: v = g_sub1[-(int)(y / -1.5f)]; break;
    case 0x38: v = g_sub2[-(int)(y / -1.5f)]; break;
    case 0x39: v = g_sub3[-(int)(y / -1.5f)]; break;
    case 0x3a: v = g_sub4[-(int)(y / -1.5f)]; break;
    case 0x3b: v = g_sub5[-(int)(y / -1.5f)]; break;
    case 0x3c: v = g_t528910[-(int)(y / -1.8f)]; break;
    case 0x3d: v = g_t5288f4[-(int)(y / -1.8f)]; break;
    case 0x3e: v = g_t5288d8[-(int)(y / -1.8f)]; break;
    case 0x3f: v = g_t5288bc[-(int)(y / -1.8f)]; break;
    case 0x40: v = g_t5288a0[-(int)(y / -1.8f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x004982e0
void CMapGrid::AppendSub_4982e0(int square, double y)
{
    char buf[8];
    int v = 0;
    int tC[8] = { 7, 0x29, 0x2a, 0x33, 0x34, 0x3d, 0x3e, 0x3f };
    int tF[8] = { 7, 0x2c, 0x2d, 0x36, 0x37, 0x40, 0x41, 0x42 };
    int tD[8] = { 7, 0x2f, 0x30, 0x39, 0x3a, 0x43, 0x44, 0x45 };
    int tA[8] = { 7, 0x47, 0x48, 0x51, 0x52, 0x5b, 0x5c, 0x5d };
    int tE[8] = { 7, 0x4a, 0x4b, 0x54, 0x55, 0x5e, 0x5f, 0x60 };
    int tB[8] = { 7, 0x4d, 0x4e, 0x57, 0x58, 0x61, 0x62, 0x63 };
    switch (square) {
    case 0x36: v = (tB + 1)[-(int)(y / -1.5f)]; break;
    case 0x37: v = (tE + 1)[-(int)(y / -1.5f)]; break;
    case 0x38: v = (tA + 1)[-(int)(y / -1.5f)]; break;
    case 0x39: v = (tD + 1)[-(int)(y / -1.5f)]; break;
    case 0x3a: v = (tF + 1)[-(int)(y / -1.5f)]; break;
    case 0x3b: v = (tC + 1)[-(int)(y / -1.5f)]; break;
    case 0x3c: v = g_t528910[-(int)(y / -1.8f)]; break;
    case 0x3d: v = g_t5288f4[-(int)(y / -1.8f)]; break;
    case 0x3e: v = g_t5288d8[-(int)(y / -1.8f)]; break;
    case 0x3f: v = g_t5288bc[-(int)(y / -1.8f)]; break;
    case 0x40: v = g_t5288a0[-(int)(y / -1.8f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x00498670
void CMapGrid::AppendSub_498670(int square, double y)
{
    char buf[8];
    int v = 0;
    int tB[8] = { 0x7, 0xb, 0xc, 0x15, 0x16, 0x17, 0x18, 0x19 };
    int tC[8] = { 0x7, 0xd, 0xe, 0x1a, 0x1b, 0x1c, 0x1d, 0x2 };
    int tI[9] = { 0x8, 0xf, 0x10, 0x29, 0x2a, 0x2b, 0x1f, 0x20, 0x21 };
    int tJ[9] = { 0x8, 0x11, 0x12, 0x2c, 0x2d, 0x2e, 0x22, 0x23, 0x24 };
    int tF[9] = { 0x8, 0x13, 0x1, 0x2f, 0x30, 0x31, 0x25, 0x26, 0x27 };
    int tK[10] = { 0x9, 0x5, 0x33, 0x34, 0x35, 0x3d, 0x3e, 0x3f, 0x5b, 0x5c };
    int tE[9] = { 0x8, 0x36, 0x37, 0x38, 0x40, 0x41, 0x42, 0x5d, 0x5e };
    int tG[9] = { 0x8, 0x39, 0x3a, 0x3b, 0x43, 0x44, 0x45, 0x5f, 0x60 };
    int tD[9] = { 0x8, 0x47, 0x48, 0x49, 0x51, 0x52, 0x53, 0x61, 0x62 };
    int tH[9] = { 0x8, 0x4a, 0x4b, 0x4c, 0x54, 0x55, 0x56, 0x63, 0x9 };
    int tA[7] = { 0x6, 0x4d, 0x4e, 0x4f, 0x57, 0x58, 0x59 };
    switch (square) {
    case 0x36: v = (tA + 1)[-(int)(y / -1.5f)]; break;
    case 0x37: v = (tH + 1)[-(int)(y / -1.5f)]; break;
    case 0x38: v = (tD + 1)[-(int)(y / -1.5f)]; break;
    case 0x39: v = (tG + 1)[-(int)(y / -1.5f)]; break;
    case 0x3a: v = (tE + 1)[-(int)(y / -1.5f)]; break;
    case 0x3b: v = (tK + 1)[-(int)(y / -1.5f)]; break;
    case 0x3c: v = (tF + 1)[-(int)(y / -1.8f)]; break;
    case 0x3d: v = (tJ + 1)[-(int)(y / -1.8f)]; break;
    case 0x3e: v = (tI + 1)[-(int)(y / -1.8f)]; break;
    case 0x3f: v = (tC + 1)[-(int)(y / -1.8f)]; break;
    case 0x40: v = (tB + 1)[-(int)(y / -1.8f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x00498c10
void CMapGrid::AppendSub_498c10(int square, double y)
{
    char buf[8];
    int v = 0;
    int tF[14] = { 0xd, 0xb, 0xc, 0xd, 0xe, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1f, 0x20, 0x21, 0x22 };
    int tE[14] = { 0xd, 0xf, 0x10, 0x11, 0x12, 0x1a, 0x1b, 0x1c, 0x1d, 0x2, 0x23, 0x24, 0x25, 0x26 };
    int tC[9] = { 0x8, 0x47, 0x48, 0x49, 0x51, 0x52, 0x5b, 0x5c, 0x5d };
    int tB[9] = { 0x8, 0x4a, 0x4b, 0x4c, 0x53, 0x54, 0x5e, 0x5f, 0x60 };
    int tD[9] = { 0x8, 0x4d, 0x4e, 0x4f, 0x55, 0x56, 0x61, 0x62, 0x63 };
    int tA[6] = { 0x5, 0x7, 0x57, 0x58, 0x59, 0x8 };
    switch (square) {
    case 0x38: v = (tA + 1)[-(int)(y / -1.5f)]; break;
    case 0x39: v = (tD + 1)[-(int)(y / -1.5f)]; break;
    case 0x3a: v = (tB + 1)[-(int)(y / -1.5f)]; break;
    case 0x3b: v = (tC + 1)[-(int)(y / -1.5f)]; break;
    case 0x3c: v = g_sub3[-(int)(y / -1.8f)]; break;
    case 0x3d: v = g_sub4[-(int)(y / -1.8f)]; break;
    case 0x3e: v = g_sub5[-(int)(y / -1.8f)]; break;
    case 0x3f: v = (tE + 1)[-(int)(y / -1.8f)]; break;
    case 0x40: v = (tF + 1)[-(int)(y / -1.8f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x00498ff0
//   (was 96%: declaring `v` before the tables makes cl copy `this` first and load 9 into ecx)
void CMapGrid::AppendSub_498ff0(int square, double y)
{
    char buf[8];
    int v = 0;
    int t2[11] = { 0x9, 0xb, 0xc, 0xd, 0x15, 0x16, 0x17, 0x1f, 0x20, 0x21, 0x22 };
    int t1[10] = { 0x9, 0xe, 0xf, 0x10, 0x18, 0x19, 0x1a, 0x23, 0x24, 0x25 };
    int t0[9] = { 0x9, 0x11, 0x12, 0x13, 0x1b, 0x1c, 0x1d, 0x26, 0x27 };
    switch (square) {
    case 0x2d: v = g_sub0[-(int)(y / -1.2f)]; break;
    case 0x2e: v = g_sub1[-(int)(y / -1.2f)]; break;
    case 0x2f: v = g_sub2[-(int)(y / -1.2f)]; break;
    case 0x30: v = g_sub3[-(int)(y / -1.5f)]; break;
    case 0x31: v = g_sub4[-(int)(y / -1.5f)]; break;
    case 0x32: v = g_sub5[-(int)(y / -1.5f)]; break;
    case 0x33: v = (t0 + 1)[-(int)(y / -1.5f)]; break;
    case 0x34: v = (t1 + 1)[-(int)(y / -1.5f)]; break;
    case 0x35: v = (t2 + 1)[-(int)(y / -1.5f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x00499280 (worker BN: `char buf[5]': cl packs an 8-byte buf into a dead table's slot, not a 5-byte one)
void CMapGrid::AppendSub_499280(int square, double y)
{
    char buf[5];
    int tA[3] = { 0x2, 0xb, 0xc };
    int tB[4] = { 0x3, 0xd, 0xe, 0xf };
    int tD[5] = { 0x4, 0x10, 0x11, 0x12, 0x13 };
    int tE[6] = { 0x5, 0x15, 0x16, 0x1f, 0x20, 0x21 };
    int tH[9] = { 0x8, 0x18, 0x19, 0x22, 0x23, 0x24, 0x29, 0x2a, 0x2b };
    int tG[9] = { 0x8, 0x1b, 0x1c, 0x25, 0x26, 0x27, 0x2c, 0x2d, 0x2e };
    int tI[10] = { 0x9, 0x33, 0x34, 0x35, 0x3d, 0x3e, 0x3f, 0x2f, 0x30, 0x31 };
    int tF[7] = { 0x6, 0x36, 0x37, 0x38, 0x40, 0x41, 0x42 };
    int tC[4] = { 0x3, 0x39, 0x3a, 0x3b };
    int v = 0;
    switch (square) {
    case 0x2d: v = (tC + 1)[-(int)(y / -1.2f)]; break;
    case 0x2e: v = (tF + 1)[-(int)(y / -1.2f)]; break;
    case 0x2f: v = (tI + 1)[-(int)(y / -1.2f)]; break;
    case 0x30: v = (tG + 1)[-(int)(y / -1.5f)]; break;
    case 0x31: v = (tH + 1)[-(int)(y / -1.5f)]; break;
    case 0x32: v = (tE + 1)[-(int)(y / -1.5f)]; break;
    case 0x33: v = (tD + 1)[-(int)(y / -1.5f)]; break;
    case 0x34: v = (tB + 1)[-(int)(y / -1.5f)]; break;
    case 0x35: v = (tA + 1)[-(int)(y / -1.5f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x00499640
void CMapGrid::AppendSub_499640(int square, double y)
{
    char buf[8];
    int v = 0;
    int tA[5] = { 0x4, 0x2, 0x1f, 0x20, 0x21 };
    int tD[10] = { 0x9, 0xb, 0xc, 0xd, 0x15, 0x16, 0x17, 0x22, 0x23, 0x24 };
    int tI[12] = { 0xb, 0x29, 0x2a, 0xe, 0xf, 0x10, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27 };
    int tH[12] = { 0xb, 0x2b, 0x2c, 0x11, 0x12, 0x13, 0x1b, 0x1c, 0x1d, 0x51, 0x52, 0x53 };
    int tF[12] = { 0xb, 0x2d, 0x2e, 0x33, 0x34, 0x35, 0x3d, 0x3e, 0x3f, 0x54, 0x55, 0x56 };
    int tE[12] = { 0xb, 0x2f, 0x30, 0x36, 0x37, 0x38, 0x40, 0x41, 0x42, 0x57, 0x58, 0x59 };
    int tG[12] = { 0xb, 0x31, 0x4, 0x39, 0x3a, 0x3b, 0x43, 0x44, 0x45, 0x5b, 0x5c, 0x5d };
    int tB[9] = { 0x8, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x5e, 0x5f, 0x60 };
    int tC[9] = { 0x8, 0x4c, 0x4d, 0x4e, 0x4f, 0x7, 0x61, 0x62, 0x63 };
    switch (square) {
    case 0x30: v = (tC + 1)[-(int)(y / -1.5f)]; break;
    case 0x31: v = (tB + 1)[-(int)(y / -1.5f)]; break;
    case 0x32: v = (tG + 1)[-(int)(y / -1.5f)]; break;
    case 0x33: v = (tE + 1)[-(int)(y / -1.5f)]; break;
    case 0x34: v = (tF + 1)[-(int)(y / -1.5f)]; break;
    case 0x35: v = (tH + 1)[-(int)(y / -1.5f)]; break;
    case 0x36: v = (tI + 1)[-(int)(y / -1.5f)]; break;
    case 0x37: v = (tD + 1)[-(int)(y / -1.5f)]; break;
    case 0x38: v = (tA + 1)[-(int)(y / -1.5f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x00499b80
void CMapGrid::AppendSub_499b80(int square, double y)
{
    char buf[8];
    int v = 0;
    int tI[9] = { 0x9, 0xc, 0xd, 0x15, 0x16, 0x17, 0x1f, 0x20, 0x21 };
    int tH[9] = { 0x9, 0xf, 0x10, 0x18, 0x19, 0x1a, 0x22, 0x23, 0x24 };
    int tF[9] = { 0x9, 0x12, 0x13, 0x1b, 0x1c, 0x1d, 0x25, 0x26, 0x27 };
    int tD[9] = { 0x9, 0x2a, 0x2b, 0x33, 0x34, 0x35, 0x3d, 0x3e, 0x3f };
    int tB[9] = { 0x9, 0x2d, 0x2e, 0x36, 0x37, 0x38, 0x40, 0x41, 0x42 };
    int tA[9] = { 0x9, 0x30, 0x31, 0x39, 0x3a, 0x3b, 0x43, 0x44, 0x45 };
    int tE[9] = { 0x9, 0x48, 0x49, 0x51, 0x52, 0x53, 0x5b, 0x5c, 0x5d };
    int tG[9] = { 0x9, 0x4b, 0x4c, 0x54, 0x55, 0x56, 0x5e, 0x5f, 0x60 };
    int tC[9] = { 0x9, 0x4e, 0x4f, 0x57, 0x58, 0x59, 0x61, 0x62, 0x63 };
    switch (square) {
    case 0x24: v = (tC + 1)[-(int)(y / -1.2f)]; break;
    case 0x25: v = (tG + 1)[-(int)(y / -1.2f)]; break;
    case 0x26: v = (tE + 1)[-(int)(y / -1.2f)]; break;
    case 0x27: v = (tA + 1)[-(int)(y / -1.2f)]; break;
    case 0x28: v = (tB + 1)[-(int)(y / -1.2f)]; break;
    case 0x29: v = (tD + 1)[-(int)(y / -1.2f)]; break;
    case 0x2a: v = (tF + 1)[-(int)(y / -1.2f)]; break;
    case 0x2b: v = (tH + 1)[-(int)(y / -1.2f)]; break;
    case 0x2c: v = (tI + 1)[-(int)(y / -1.2f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x0049a030
void CMapGrid::AppendSub_49a030(int square, double y)
{
    char buf[8];
    int v = 0;
    switch (square) {
    case 0x24: v = g_sub0[-(int)(y / -1.2f)]; break;
    case 0x25: v = g_sub1[-(int)(y / -1.2f)]; break;
    case 0x26: v = g_sub2[-(int)(y / -1.2f)]; break;
    case 0x27: v = g_sub3[-(int)(y / -1.2f)]; break;
    case 0x28: v = g_sub4[-(int)(y / -1.2f)]; break;
    case 0x29: v = g_sub5[-(int)(y / -1.2f)]; break;
    case 0x2a: v = g_sub6[-(int)(y / -1.2f)]; break;
    case 0x2b: v = g_sub7[-(int)(y / -1.2f)]; break;
    case 0x2c: v = g_sub8[-(int)(y / -1.2f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x0049a1b0
void CMapGrid::AppendSub_49a1b0(int square, double y)
{
    char buf[8];
    int v = 0;
    switch (square) {
    case 0x27: v = g_sub0[-(int)(y / -1.2f)]; break;
    case 0x28: v = g_sub1[-(int)(y / -1.2f)]; break;
    case 0x29: v = g_sub2[-(int)(y / -1.2f)]; break;
    case 0x2a: v = g_sub3[-(int)(y / -1.2f)]; break;
    case 0x2b: v = g_sub4[-(int)(y / -1.2f)]; break;
    case 0x2c: v = g_sub5[-(int)(y / -1.2f)]; break;
    case 0x2d: v = g_sub6[-(int)(y / -1.2f)]; break;
    case 0x2e: v = g_sub7[-(int)(y / -1.2f)]; break;
    case 0x2f: v = g_sub8[-(int)(y / -1.2f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x0049a330
void CMapGrid::AppendSub_49a330(int square, double y)
{
    char buf[8];
    int v = 0;
    switch (square) {
    case 0x1e: v = g_sub0[-(int)(y / -1.2f)]; break;
    case 0x1f: v = g_sub1[-(int)(y / -1.2f)]; break;
    case 0x20: v = g_sub2[-(int)(y / -1.2f)]; break;
    case 0x21: v = g_sub3[-(int)(y / -1.2f)]; break;
    case 0x22: v = g_sub4[-(int)(y / -1.2f)]; break;
    case 0x23: v = g_sub5[-(int)(y / -1.2f)]; break;
    case 0x24: v = g_sub6[-(int)(y / -1.2f)]; break;
    case 0x25: v = g_sub7[-(int)(y / -1.2f)]; break;
    case 0x26: v = g_sub8[-(int)(y / -1.2f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x0049a4b0 (worker BN: `char buf[5]', see 0x499280)
void CMapGrid::AppendSub_49a4b0(int square, double y)
{
    char buf[5];
    int v = 0;
    int tA[4] = { 0x3, 0x1f, 0x20, 0x21 };
    int tJ[10] = { 0x9, 0xb, 0xc, 0xd, 0x15, 0x16, 0x17, 0x22, 0x23, 0x24 };
    int tI[10] = { 0x9, 0xe, 0xf, 0x10, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27 };
    int tG[10] = { 0x9, 0x11, 0x12, 0x13, 0x1b, 0x1c, 0x1d, 0x3d, 0x3e, 0x3f };
    int tE[10] = { 0x9, 0x29, 0x2a, 0x2b, 0x33, 0x34, 0x35, 0x40, 0x41, 0x42 };
    int tD[10] = { 0x9, 0x2c, 0x2d, 0x2e, 0x36, 0x37, 0x38, 0x43, 0x44, 0x45 };
    int tC[10] = { 0x9, 0x2f, 0x30, 0x31, 0x39, 0x3a, 0x3b, 0x5b, 0x5c, 0x5d };
    int tF[10] = { 0x9, 0x47, 0x48, 0x49, 0x51, 0x52, 0x53, 0x5e, 0x5f, 0x60 };
    int tH[10] = { 0x9, 0x4a, 0x4b, 0x4c, 0x54, 0x55, 0x56, 0x61, 0x62, 0x63 };
    int tB[7] = { 0x6, 0x4d, 0x4e, 0x4f, 0x57, 0x58, 0x59 };
    switch (square) {
    case 0x24: v = (tB + 1)[-(int)(y / -1.2f)]; break;
    case 0x25: v = (tH + 1)[-(int)(y / -1.2f)]; break;
    case 0x26: v = (tF + 1)[-(int)(y / -1.2f)]; break;
    case 0x27: v = (tC + 1)[-(int)(y / -1.2f)]; break;
    case 0x28: v = (tD + 1)[-(int)(y / -1.2f)]; break;
    case 0x29: v = (tE + 1)[-(int)(y / -1.2f)]; break;
    case 0x2a: v = (tG + 1)[-(int)(y / -1.2f)]; break;
    case 0x2b: v = (tI + 1)[-(int)(y / -1.2f)]; break;
    case 0x2c: v = (tJ + 1)[-(int)(y / -1.2f)]; break;
    case 0x2d: v = (tA + 1)[-(int)(y / -1.2f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x0049aa00 (worker BN: `char buf[5]', see 0x499280)
void CMapGrid::AppendSub_49aa00(int square, double y)
{
    char buf[5];
    int v = 0;
    int tB[7] = { 0x6, 0x15, 0x16, 0x17, 0x1f, 0x20, 0x21 };
    int tJ[10] = { 0x9, 0xb, 0xc, 0xd, 0x18, 0x19, 0x1a, 0x22, 0x23, 0x24 };
    int tI[10] = { 0x9, 0xe, 0xf, 0x10, 0x1b, 0x1c, 0x1d, 0x25, 0x26, 0x27 };
    int tG[10] = { 0x9, 0x11, 0x12, 0x13, 0x33, 0x34, 0x35, 0x3d, 0x3e, 0x3f };
    int tE[10] = { 0x9, 0x29, 0x2a, 0x2b, 0x36, 0x37, 0x38, 0x40, 0x41, 0x42 };
    int tD[10] = { 0x9, 0x2c, 0x2d, 0x2e, 0x39, 0x3a, 0x3b, 0x43, 0x44, 0x45 };
    int tC[10] = { 0x9, 0x2f, 0x30, 0x31, 0x51, 0x52, 0x53, 0x5b, 0x5c, 0x5d };
    int tF[10] = { 0x9, 0x47, 0x48, 0x49, 0x54, 0x55, 0x56, 0x5e, 0x5f, 0x60 };
    int tH[10] = { 0x9, 0x4a, 0x4b, 0x4c, 0x57, 0x58, 0x59, 0x61, 0x62, 0x63 };
    int tA[4] = { 0x3, 0x4d, 0x4e, 0x4f };
    switch (square) {
    case 0x26: v = (tA + 1)[-(int)(y / -1.2f)]; break;
    case 0x27: v = (tH + 1)[-(int)(y / -1.2f)]; break;
    case 0x28: v = (tF + 1)[-(int)(y / -1.2f)]; break;
    case 0x29: v = (tC + 1)[-(int)(y / -1.2f)]; break;
    case 0x2a: v = (tD + 1)[-(int)(y / -1.2f)]; break;
    case 0x2b: v = (tE + 1)[-(int)(y / -1.2f)]; break;
    case 0x2c: v = (tG + 1)[-(int)(y / -1.2f)]; break;
    case 0x2d: v = (tI + 1)[-(int)(y / -1.2f)]; break;
    case 0x2e: v = (tJ + 1)[-(int)(y / -1.2f)]; break;
    case 0x2f: v = (tB + 1)[-(int)(y / -1.2f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x0049af50
void CMapGrid::AppendSub_49af50(int square, double y)
{
    char buf[8];
    int t[7] = { 6, 0x15, 0x16, 0x17, 0x1f, 0x20, 0x21 };
    int v = 0;
    switch (square) {
    case 0x1e: v = g_sub0[-(int)(y / -1.2f)]; break;
    case 0x1f: v = g_sub1[-(int)(y / -1.2f)]; break;
    case 0x20: v = g_sub2[-(int)(y / -1.2f)]; break;
    case 0x21: v = g_sub3[-(int)(y / -1.2f)]; break;
    case 0x22: v = g_sub4[-(int)(y / -1.2f)]; break;
    case 0x23: v = g_sub5[-(int)(y / -1.2f)]; break;
    case 0x24: v = g_sub6[-(int)(y / -1.2f)]; break;
    case 0x25: v = g_sub7[-(int)(y / -1.2f)]; break;
    case 0x26: v = (t + 1)[-(int)(y / -1.2f)]; break;
    }
    if (v >= 0)
        strcat(m_name, _itoa(v, buf, 10));
}

// FUNCTION: SH3 0x0049b110
void CMapGrid::DrawPart_49b110()
{
    DrawGridLine(3.5f, 51.0f, 6.5f, 51.0f);
    GridLineTo(6.5f, 47.4f);
    GridLineTo(11.3f, 47.4f);
    GridLineTo(11.3f, 45.6f);
    GridLineTo(10.1f, 45.6f);
    GridLineTo(10.1f, 44.7f);
    GridLineTo(6.5f, 44.7f);
    GridLineTo(6.5f, 43.8f);
    GridLineTo(3.0f, 43.8f);
    GridLineTo(3.0f, 42.9f);
    GridLineTo(-0.7f, 42.9f);
    GridLineTo(-0.7f, 45.6f);
    GridLineTo(-1.0f, 45.6f);
    GridLineTo(-1.0f, 48.3f);
    GridLineTo(0.5f, 48.3f);
    GridLineTo(0.5f, 49.2f);
    GridLineTo(2.0f, 49.2f);
    GridLineTo(2.0f, 50.1f);
    GridLineTo(3.5f, 50.1f);
    GridLineTo(3.5f, 51.0f);
}

// FUNCTION: SH3 0x0049b5f0
void CMapGrid::DrawPart_49b5f0()
{
    DrawGridLine(17.0f, 53.7f, 21.5f, 53.7f);
    GridLineTo(21.5f, 45.6f);
    GridLineTo(11.3f, 45.6f);
    GridLineTo(11.3f, 47.4f);
    GridLineTo(6.5f, 47.4f);
    GridLineTo(6.5f, 51.9f);
    GridLineTo(9.5f, 51.9f);
    GridLineTo(9.5f, 52.8f);
    GridLineTo(17.0f, 52.8f);
    GridLineTo(17.0f, 53.7f);
}

// FUNCTION: SH3 0x0049b860 (one countdown local `cnt' for both loops: cntY from the entry, cntX assigned in front of the second loop (fableS12: sh3.exe loads cntX between the nx test and its `jle', i.e. a statement in front of the loop; with the argument itself counted down ours loaded it behind the guard and ny / the nx count stood in each other's registers); nx / ny reused; dx/x/y/dy/nx/ny order (pb34: x first fixed the x/y slots))
// (the former stub_49b860 placeholder; draft enabled 2026-11-10 seventh sweep)
void CMapGrid::DrawSubGrid(int nx, int stepX, int cntX, int ny, int stepY, int cntY, float x0, float y0,
                           float x1, float y1, int padL, int padR, int padT, int padB)
{
    float dx = (x1 - x0) / nx;
    float x = x0; int cnt = cntY;  // the countdown to the next major line: sh3.exe keeps it in edi from the entry (x declared first: y homes in cntY's slot, x in the frame)
    float y = y0;
    float dy = (y0 - y1) / ny;
    nx = nx - 1 + padL + padR;    // nx reused: sh3.exe keeps the count in its argument slot
    ny = ny - 1 + padB + padT;    // ny reused like nx: ny is loaded at the entry as in sh3.exe
    if (padL)
        x = x0 - dx;
    if (padT)
        y = dy + y0;
    for (int i = 0; i < ny; i++) {
        if (--cnt == 0) {
            m_color = m_colors[1];
            cnt = stepY;
        } else
            m_color = m_colors[2];
        y -= dy;
        DrawGridLine(x0, y, x1, y);
    }
    cnt = cntX;
    for (int j = 0; j < nx; j++) {
        if (--cnt == 0) {
            m_color = m_colors[1];
            cnt = stepX;
        } else
            m_color = m_colors[2];
        x += dx;
        DrawGridLine(x, y0, x, y1);
    }
    m_color = m_colors[0];
}
//
//
//

// FUNCTION: SH3 0x0049b9a0
void CMapGrid::DrawSquare(float x0, float y0, float x1, float y1)
{
    DrawGridLine(x0, y0, x1, y0);
    DrawGridLine(x1, y0, x1, y1);
    DrawGridLine(x1, y1, x0, y1);
    DrawGridLine(x0, y1, x0, y0);
    if (m_24)
        DrawSubGrid(9, 3, 3, 9, 3, 3, x0, y0, x1, y1, 0, 0, 0, 0);
}

// FUNCTION: SH3 0x0049ba10
void CMapGrid::DrawRow(int row, int n, float y0, float y1, float xmin, float xmax)
{
    float x = -(float)g_gridRowTop[row];
    float w = (float)g_gridRowStep[row] * 9.0f;
    for (int i = 0; i < n; i++) {
        float x2 = w + x;
        if (x < xmax && x2 > xmin)
            DrawSquare(x, y1, x2, y0);
        x = x2;
    }
}

// FUNCTION: SH3 0x0049baa0
void CMapGrid::DrawRowNames(int row, float a, float b)
{
    float w = (float)g_gridRowStep[row] * 9.0f;
    float x = w * 0.5f - g_gridRowTop[row];
    int n = g_gridRowCount[row];
    float y = (row + 0.5) * (0.9f * 9.0) - 38.1f;
    for (int i = 0; i < n; i++) {
        g_pGridText(g_gridNames[row * 14 + i], x, y);
        x += w;
    }
}

// FUNCTION: SH3 0x0049bb30
void CMapGrid::DrawSubLabels9(float x, float y, float w)
{
    char buf[8];
    float yy = y - 0.45f;
    for (int r = 0; r < 9; r++) {
        float xx = w * 0.5f + x;
        for (int c = 0; c < 9; c++) {
            sprintf(buf, "%d%d", r / 3 * 3 + c / 3 + 1, r % 3 * 3 + c % 3 + 1);
            g_pGridLabel(buf, xx, yy);
            xx += w;
        }
        yy -= 0.9f;
    }
}

// FUNCTION: SH3 0x0049bc00
void CMapGrid::DrawLabels_49bc00(float x, float y, float w)
{
    char buf[8];
    float yy = y - 0.45f;
    for (int r = 0; r < 9; r += 3) {
        float xx = w * 0.5f + x;
        for (int c = 0; c < 9; c++) {
            sprintf(buf, "%d%d", c / 3 + 1, c % 3 + 1 + r);
            g_pGridLabel(buf, xx, yy);
            xx += w;
        }
        yy -= 0.9f;
    }
}

// FUNCTION: SH3 0x0049bcb0
void CMapGrid::DrawLabels_49bcb0(float x, float y, float w)
{
    char buf[8];
    float yy = y - 0.45f;
    for (int r = 0; r < 6; r++) {
        float xx = w * 0.5f + x;
        for (int c = 0; c < 9; c++) {
            sprintf(buf, "%d%d", r / 3 * 3 + 4 + c / 3, r % 3 * 3 + 1 + c % 3);
            g_pGridLabel(buf, xx, yy);
            xx += w;
        }
        yy -= 0.9f;
    }
}

// FUNCTION: SH3 0x0049bd80
void CMapGrid::DrawLabels_49bd80(float x, float y, float w)
{
    char buf[8];
    float yy = y - 0.45f;
    for (int r = 0; r < 5; r++) {
        float xx = w * 0.5f + x;
        for (int c = 0; c < 6; c++) {
            int n = c / 2 + 1;
            if (r == 4 && c % 2)
                sprintf(buf, "0%d", n);
            else
                sprintf(buf, "%d%d", n, c % 2 + 1 + r % 5 * 2);
            g_pGridLabel(buf, xx, yy);
            xx += w;
        }
        yy -= 0.9f;
    }
}

// FUNCTION: SH3 0x0049be60
void CMapGrid::DrawLabels_49be60(float x, float y, float w)
{
    char buf[8];
    float yy = y - 0.45f;
    for (int r = 2; r < 9; r++) {
        float xx = w * 0.5f + x;
        for (int c = 0; c < 9; c++) {
            sprintf(buf, "%d%d", r / 3 * 3 + 1 + c / 3, r % 3 * 3 + 1 + c % 3);
            g_pGridLabel(buf, xx, yy);
            xx += w;
        }
        yy -= 0.9f;
    }
}

// FUNCTION: SH3 0x0049bf30
void CMapGrid::DrawLabels_49bf30(float x, float y, float w, int a, int nx, int ny)
{
    char buf[8];
    float yy = y - 0.45f;
    for (int r = 0; r < ny; r++) {
        float xx = w * 0.5f + x;
        for (int c = 0; c < nx; c++) {
            sprintf(buf, "%d%d", a, r * 3 + 1 + c);
            g_pGridLabel(buf, xx, yy);
            xx += w;
        }
        yy -= 0.9f;
    }
}

// FUNCTION: SH3 0x0049bff0
void CMapGrid::DrawLabels_49bff0(float x, float y, float w, int a, int nx, int ny)
{
    char buf[8];
    float yy = y - 0.45f;
    for (int r = 0; r < ny; r++) {
        float xx = w * 0.5f + x;
        for (int c = 0; c < nx; c++) {
            int n = c + 1 + r * 2;
            if (r == 4 && c == 1)
                sprintf(buf, "0%d", a);
            else
                sprintf(buf, "%d%d", a, n);
            g_pGridLabel(buf, xx, yy);
            xx += w;
        }
        yy -= 0.9f;
    }
}

// FUNCTION: SH3 0x0049c0d0
void CMapGrid::DrawLabels_49c0d0(float x, float y, float w, int a, int nx, int ny)
{
    char buf[8];
    float yy = y - 0.45f;
    for (int r = 0; r < ny; r++) {
        float xx = w * 0.5f + x;
        for (int c = 0; c < nx; c++) {
            int n = r * 5 + 1 + c;
            if (r == 1 && c == 4)
                sprintf(buf, "0%d", a);
            else
                sprintf(buf, "%d%d", a, n);
            g_pGridLabel(buf, xx, yy);
            xx += w;
        }
        yy -= 0.9f;
    }
}

// FUNCTION: SH3 0x0049c1b0
void CMapGrid::DrawLabels_49c1b0(float x, float y, float w, int a, int nx, int ny)
{
    char buf[8];
    float yy = y - 0.45f;
    for (int r = 0; r < ny; r++) {
        float xx = w * 0.5f + x;
        for (int c = 0; c < nx; c++) {
            sprintf(buf, "%d%d", a, r * 4 + 1 + c);
            g_pGridLabel(buf, xx, yy);
            xx += w;
        }
        yy -= 0.9f;
    }
}
#define MG_DL_PINS for (int zp0 = 0; zp0 < 0; zp0++) ; for (int zp1 = 0; zp1 < 0; zp1++) ; for (int zp2 = 0; zp2 < 0; zp2++) ; for (int zp3 = 0; zp3 < 0; zp3++) ; for (int zp4 = 0; zp4 < 0; zp4++) ; for (int zp5 = 0; zp5 < 0; zp5++) ; for (int zp6 = 0; zp6 < 0; zp6++) ; for (int zp7 = 0; zp7 < 0; zp7++) ; for (int zp8 = 0; zp8 < 0; zp8++) ; for (int zp9 = 0; zp9 < 0; zp9++) ; for (int zp10 = 0; zp10 < 0; zp10++) ; for (int zp11 = 0; zp11 < 0; zp11++) ; for (int zp12 = 0; zp12 < 0; zp12++) ; for (int zp13 = 0; zp13 < 0; zp13++) ; for (int zp14 = 0; zp14 < 0; zp14++) ; for (int zp15 = 0; zp15 < 0; zp15++) ; for (int zp16 = 0; zp16 < 0; zp16++) ; for (int zp17 = 0; zp17 < 0; zp17++) ; for (int zp18 = 0; zp18 < 0; zp18++) ; for (int zp19 = 0; zp19 < 0; zp19++) ; for (int zp20 = 0; zp20 < 0; zp20++) ; for (int zp21 = 0; zp21 < 0; zp21++) ; for (int zp22 = 0; zp22 < 0; zp22++) ; for (int zp23 = 0; zp23 < 0; zp23++) ; for (int zp24 = 0; zp24 < 0; zp24++) ; for (int zp25 = 0; zp25 < 0; zp25++) ; for (int zp26 = 0; zp26 < 0; zp26++) ; for (int zp27 = 0; zp27 < 0; zp27++) ; for (int zp28 = 0; zp28 < 0; zp28++) ; for (int zp29 = 0; zp29 < 0; zp29++) ;  // FITTED (pin pass): 30 zero-trip loops, each its own local: the IL-local count that decides where cl schedules lea ecx,buf before the sprintf arguments (codegen-recipes items 92, 94); no code
// FUNCTION: SH3 0x0049c270 (pin pass: MATCH with MG_DL_PINS on the brace line; without it the original schedules `lea ecx,buf` before the sprintf arguments; not an ordinal tie (0..63 sweep), expression forms tried)
void CMapGrid::DrawLabels_49c270()
{ MG_DL_PINS 
    char buf[8];
    float yy = 65.85f;
    for (int r = 3; r < 9; r++) {
        float xx = -43.275f;
        for (int c = 0; c < 9; c++) {
            sprintf(buf, "%d%d", r / 3 * 3 + c / 3, r % 3 * 3 + c % 3 + 1);
            g_pGridLabel(buf, xx, yy);
            xx += 2.25f;
        }
        yy -= 0.9f;
    }
    g_pGridLabel("17", -36.525f, 66.75f);
    g_pGridLabel("18", -34.275f, 66.75f);
    g_pGridLabel("19", -32.025f, 66.75f);
    g_pGridLabel("27", -29.775f, 66.75f);
    g_pGridLabel("28", -27.525f, 66.75f);
    g_pGridLabel("29", -25.275f, 66.75f);
    DrawLabels_49c1b0(-44.4f, 60.9f, 1.8f, 9, 4, 2);
}

// FUNCTION: SH3 0x0049c3d0
void CMapGrid::DrawLabels_49c3d0()
{
    DrawLabels_49bd80(-15.5f, 60.9f, 1.8f);
    DrawLabels_49bf30(-16.0f, 56.4f, 1.5f, 4, 3, 3);
    DrawLabels_49bf30(-11.5f, 56.4f, 1.5f, 5, 3, 3);
    DrawLabels_49bf30(-16.0f, 53.7f, 1.5f, 7, 3, 3);
    DrawLabels_49bf30(-11.5f, 53.7f, 1.5f, 8, 3, 3);
    DrawLabels_49bf30(-7.0f, 53.7f, 1.5f, 9, 3, 3);
    g_pGridLabel("61", -6.25f, 55.95f);
    g_pGridLabel("62", -4.75f, 55.95f);
    g_pGridLabel("64", -6.25f, 55.05f);
    g_pGridLabel("65", -4.75f, 55.05f);
    g_pGridLabel("66", -3.25f, 55.05f);
    g_pGridLabel("67", -6.25f, 54.149998f);
    g_pGridLabel("68", -4.75f, 54.149998f);
    g_pGridLabel("69", -3.25f, 54.149998f);
}

// FUNCTION: SH3 0x0049c530
void CMapGrid::DrawLabels_49c530()
{
    DrawLabels_49bff0(-5.0f, 60.9f, 1.8f, 1, 2, 5);
    DrawLabels_49c0d0(-1.4f, 60.9f, 1.8f, 2, 5, 2);
    DrawLabels_49bf30(-1.4f, 59.1f, 1.8f, 4, 3, 3);
    DrawLabels_49bf30(4.0f, 59.1f, 1.8f, 3, 3, 3);
    DrawLabels_49bf30(-2.5f, 56.4f, 1.5f, 5, 3, 3);
    DrawLabels_49bf30(2.0f, 56.4f, 1.5f, 6, 3, 3);
    DrawLabels_49bf30(-2.5f, 53.7f, 1.5f, 7, 3, 3);
    DrawLabels_49bf30(2.0f, 53.7f, 1.5f, 8, 3, 3);
    DrawLabels_49bff0(6.5f, 56.4f, 1.5f, 9, 2, 5);
    g_pGridLabel("05", -3.25f, 55.95f);
}

// FUNCTION: SH3 0x0049c650
void CMapGrid::DrawLabels_49c650()
{
    DrawLabels_49c1b0(7.7f, 60.9f, 1.8f, 1, 4, 2);
    DrawLabels_49c0d0(14.9f, 60.9f, 1.8f, 2, 5, 2);
    DrawLabels_49bf30(9.5f, 59.1f, 1.8f, 4, 3, 3);
    DrawLabels_49bf30(14.9f, 59.1f, 1.8f, 5, 3, 3);
    DrawLabels_49bf30(20.3f, 59.1f, 1.8f, 6, 2, 3);
    DrawLabels_49bf30(9.5f, 56.4f, 1.5f, 7, 3, 3);
    DrawLabels_49bf30(17.0f, 56.4f, 1.5f, 9, 3, 3);
    g_pGridLabel("81", 14.75f, 55.95f);
    g_pGridLabel("82", 16.25f, 55.95f);
    g_pGridLabel("83", 14.75f, 55.05f);
    g_pGridLabel("84", 16.25f, 55.05f);
    g_pGridLabel("85", 14.75f, 54.149998f);
    g_pGridLabel("86", 16.25f, 54.149998f);
    g_pGridLabel("07", 10.25f, 53.25f);
    g_pGridLabel("87", 11.75f, 53.25f);
    g_pGridLabel("88", 13.25f, 53.25f);
    g_pGridLabel("89", 14.75f, 53.25f);
    g_pGridLabel("08", 16.25f, 53.25f);
}

// FUNCTION: SH3 0x0049c810
void CMapGrid::DrawLabels_49c810()
{
    DrawLabels_49bf30(-11.5f, 51.0f, 1.5f, 1, 3, 3);
    DrawLabels_49bf30(-7.0f, 51.0f, 1.5f, 2, 3, 3);
    DrawLabels_49bf30(-11.5f, 48.3f, 1.5f, 4, 3, 3);
    DrawLabels_49bf30(-7.0f, 48.3f, 1.5f, 5, 2, 3);
    DrawLabels_49bf30(-4.0f, 48.3f, 1.5f, 6, 2, 3);
    DrawLabels_49bf30(-11.5f, 45.6f, 1.2f, 7, 3, 3);
    DrawLabels_49bf30(-7.9f, 45.6f, 1.2f, 8, 3, 3);
    DrawLabels_49bf30(-4.3f, 45.6f, 1.2f, 9, 3, 3);
    g_pGridLabel("31", -1.75f, 50.55f);
    g_pGridLabel("32", -0.25f, 50.55f);
    g_pGridLabel("33", 1.25f, 50.55f);
    g_pGridLabel("34", 2.75f, 50.55f);
    g_pGridLabel("35", -1.75f, 49.649998f);
    g_pGridLabel("36", -0.25f, 49.649998f);
    g_pGridLabel("37", 1.25f, 49.649998f);
    g_pGridLabel("38", -1.75f, 48.75f);
    g_pGridLabel("39", -0.25f, 48.75f);
}

// FUNCTION: SH3 0x0049c9c0
void CMapGrid::DrawLabels_49c9c0(float x, float y, float w, int a)
{
    char buf[8];
    float yy = y - 0.45f;
    for (int r = 0; r < 3; r++) {
        float xx = w * 0.5f + x;
        for (int c = 1; c < 3; c++) {
            sprintf(buf, "%d%d", a, r * 3 + 1 + c);
            g_pGridLabel(buf, xx, yy);
            xx += w;
        }
        yy -= 0.9f;
    }
}
extern CMapGrid g_MapGrid; CMapGrid* g_pMapGrid = &g_MapGrid; static double g_grid53cfb0[7] = { 100.89999997615814, 99.10000002384186, 78.69999921321869, 78.99999916553497, 52.30000126361847, 42.400001525878906, 64.00000238418579 }; double g_gridRowTop[11] = { g_grid53cfb0[6], g_grid53cfb0[4], g_grid53cfb0[5], g_grid53cfb0[5], g_grid53cfb0[4], g_grid53cfb0[0], g_grid53cfb0[0], g_grid53cfb0[0], g_grid53cfb0[1], g_grid53cfb0[2], g_grid53cfb0[3] };   // 0x53cfa8; 0x53cfb0: seven doubles no code references (sh3.exe bytes; name invented): they are the source of g_gridRowTop 0x53d018 (fableL4): a file static cl knows is never written, so the row tops' dynamic initializer folds to static data, written behind g_MapGrid (the other folded initializer), and the static itself stays in .data without a reference
inline CMapGrid::~CMapGrid() {}
inline CMapGrid::CMapGrid()
{
    m_colors[0] = 0x286c50ff;
    m_colors[1] = 0x32805a8c;
    m_colors[2] = 0x3c8a6450;
    m_colors[3] = 0x32805a8c;
    m_24 = true;
    m_25 = true;
    m_prefix[0] = 0;
    m_prefix[1] = 0;
    m_color = 0;
    m_2c = 0;
}
// FUNCTION: SH3 0x0049ca60
//   = CMapGrid scalar deleting destructor
// FUNCTION: SH3 0x0051b3b0
//   = dynamic initializer of g_MapGrid (only registers the atexit destructor)
// FUNCTION: SH3 0x0051ca00
//   = atexit destructor of g_MapGrid
CMapGrid g_MapGrid;                 // 0x53cfe8 (statically initialised, vtable 0x528af0)

// The latitude bands of the irregular squares (row = square - 0x4b / - 99): band top and the
// big square that starts below it.
struct SGridBand {
    double top;
    int id;
};
extern const SGridBand g_gridBandsA[][8];  // 0x527070
extern const SGridBand g_gridBandsB[][9];  // 0x527c70

// STUB: SH3 0x0049ca80 (the band tests are a loop over `int r', the original size; left: "CF "/"CG "
//   are loaded from the pooled literals in sh3.exe (0x49cc36 `mov edx,[0x528940]'), i.e. the
//   literals are shared with the .data name table 0x53cf4c, which is still extern here, so
//   the literal symbols do not exist yet)
void CMapGrid::AppendSub_49ca80(int square, double y)
{
    bool found = false;
    int id = 0;
    double d = 0.0;
    if (y > g_gridBandsA[square - 0x4b][0].top)
        return;
    {
        // FITTED: the seven band tests as a loop over one row index (sh3.exe 0x49cab2: one
        // strength-reduced offset `shl edx,7 / add edx,0x10` for every unrolled test).
        int r = square - 0x4b;
        for (int i = 1; i < 8; i++)
            if (y > g_gridBandsA[r][i].top && !found) {
                id = g_gridBandsA[r][i - 1].id;
                d = g_gridBandsA[r][i - 1].top - y;
                found = true;
            }


























        square -= 0x2d;
        if (id) {
            switch (id) {
            case 0x11:
                strcpy(m_name, "BF ");
                AppendSub_498ff0(square, d);
                return;
            case 0x12:
                strcpy(m_name, "BG ");
                AppendSub_499280(square, d);
                return;
            case 0x13:
                strcpy(m_name, "BH ");
                AppendSub_499640(square, d);
                return;
            case 0x19:
                strcpy(m_name, "CF ");
                AppendSub_499b80(square, d);
                return;
            case 0x1a:
                strcpy(m_name, "CG ");
                AppendSub_49a030(square, d);
                return;
            case 0x1b:
                strcpy(m_name, "CH ");
                AppendSub_49a4b0(square, d);
                return;
            case 0x1c:
                strcpy(m_name, "CJ ");
                AppendSub_49aa00(square, d);
                return;
            case 0x1d:
                strcpy(m_name, "CK ");
                AppendSub_49a1b0(square, d);
                return;
            case 0x1e:
                strcpy(m_name, "CN ");
                AppendSub_49af50(square, d);
                return;
            case 0x1f:
                strcpy(m_name, "CO ");
                AppendSub_49a330(square, d);
                return;
            }
        }
    }
}

// FUNCTION: SH3 0x0049cd30 (the band tests are a loop over `int r', as in 0x49ca80)
void CMapGrid::AppendSub_49cd30(int square, double y)
{
    bool found = false;
    int id = 0;
    double d = 0.0;
    if (y > g_gridBandsB[square - 99][0].top)
        return;
    {
        // FITTED: the eight band tests as a loop over one row index (as in 0x49ca80).
        int r = square - 99;
        for (int i = 1; i < 9; i++)
            if (y > g_gridBandsB[r][i].top && !found) {
                id = g_gridBandsB[r][i - 1].id;
                d = g_gridBandsB[r][i - 1].top - y;
                found = true;
            }
































        square -= 0x2d;
        if (id) {
            switch (id) {
            case 0x1:
                strcpy(m_name, "AD ");
                AppendSub_4979d0(square, d);
                return;
            case 0x2:
                strcpy(m_name, "AE ");
                AppendSub_497e60(square, d);
                return;
            case 0x3:
                strcpy(m_name, "AF ");
                AppendSub_497e60(square, d);
                return;
            case 0x4:
                strcpy(m_name, "AG ");
                AppendSub_497e60(square, d);
                return;
            case 0x5:
                strcpy(m_name, "AH ");
                AppendSub_497fa0(square, d);
                return;
            case 0x6:
                strcpy(m_name, "AJ ");
                AppendSub_497fa0(square, d);
                return;
            case 0x7:
                strcpy(m_name, "AK ");
                AppendSub_498120(square, d);
                return;
            case 0x8:
                strcpy(m_name, "AL ");
                AppendSub_4982e0(square, d);
                return;
            case 0x9:
                strcpy(m_name, "AM ");
                AppendSub_498120(square, d);
                return;
            case 0xa:
                strcpy(m_name, "AN ");
                AppendSub_498670(square, d);
                return;
            case 0xb:
                strcpy(m_name, "AO ");
                AppendSub_498c10(square, d);
                return;
            case 0x13:
                strcpy(m_name, "BH ");
                AppendSub_499640(square, d);
                return;
            }
        }
    }
}

// 0x49cfe0: not a function start (tail of 0x49cd30's switch, case 0x13).

// FUNCTION: SH3 0x0049d050
void CMapGrid::DrawRow0(double xmin, double xmax)
{
    DrawRow(0, 8, -38.1f, -30.0f, (float)xmin, (float)xmax);
}

// FUNCTION: SH3 0x0049d080
void CMapGrid::DrawRow1(double xmin, double xmax)
{
    DrawRow(1, 9, -30.0f, -21.9f, (float)xmin, (float)xmax);
}

// FUNCTION: SH3 0x0049d0b0
void CMapGrid::DrawRow2(double xmin, double xmax)
{
    DrawRow(2, 7, -21.9f, -13.8f, (float)xmin, (float)xmax);
}

// FUNCTION: SH3 0x0049d0e0
void CMapGrid::DrawRow3(double xmin, double xmax)
{
    DrawRow(3, 7, -13.8f, -5.7f, (float)xmin, (float)xmax);
}

// FUNCTION: SH3 0x0049d110
void CMapGrid::DrawRow4(double xmin, double xmax)
{
    DrawRow(4, 8, -5.7f, 2.4f, (float)xmin, (float)xmax);
}

// FUNCTION: SH3 0x0049d140
void CMapGrid::DrawRow5(double xmin, double xmax)
{
    DrawRow(5, 14, 2.4f, 10.5f, (float)xmin, (float)xmax);
}

// FUNCTION: SH3 0x0049d170
void CMapGrid::DrawRow6(double xmin, double xmax)
{
    DrawRow(6, 11, 10.5f, 18.6f, (float)xmin, (float)xmax);
}

// FUNCTION: SH3 0x0049d1a0
void CMapGrid::DrawRow7(double xmin, double xmax)
{
    DrawRow(7, 11, 18.6f, 26.7f, (float)xmin, (float)xmax);
}

// FUNCTION: SH3 0x0049d1d0
void CMapGrid::DrawRow8(double xmin, double xmax)
{
    DrawRow(8, 9, 26.7f, 34.8f, (float)xmin, (float)xmax);
}

// FUNCTION: SH3 0x0049d200
void CMapGrid::DrawPart_49d200()
{
    DrawGridLine(-24.7f, 42.9f, -15.1f, 42.9f);
    GridLineTo(-15.1f, 34.8f);
    GridLineTo(-24.7f, 34.8f);
    GridLineTo(-24.7f, 42.9f);
    if (m_24)
        DrawSubGrid(8, 3, 2, 9, 3, 3, -24.56f, 42.9f, -15.1f, 34.8f, 0, 0, 0, 0);
}

// FUNCTION: SH3 0x0049d320
void CMapGrid::DrawPart_49d320()
{
    DrawGridLine(-4.3f, 42.9f, 3.0f, 42.9f);
    GridLineTo(3.0f, 43.8f);
    GridLineTo(6.5f, 43.8f);
    GridLineTo(6.5f, 35.7f);
    GridLineTo(3.0f, 35.7f);
    GridLineTo(3.0f, 34.8f);
    GridLineTo(-4.3f, 34.8f);
    GridLineTo(-4.3f, 42.9f);
    if (m_24) {
        DrawSubGrid(6, 3, 3, 9, 3, 3, -4.3f, 42.9f, 3.0f, 34.8f, 0, 1, 0, 0);
        DrawSubGrid(3, 3, 3, 9, 3, 3, 3.0f, 43.8f, 6.5f, 35.7f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049d570
void CMapGrid::DrawPart_49d570()
{
    DrawGridLine(10.1f, 45.6f, 17.3f, 45.6f);
    GridLineTo(17.3f, 37.5f);
    GridLineTo(10.1f, 37.5f);
    GridLineTo(10.1f, 36.6f);
    GridLineTo(6.5f, 36.6f);
    GridLineTo(6.5f, 44.7f);
    GridLineTo(10.1f, 44.7f);
    GridLineTo(10.1f, 45.6f);
    if (m_24) {
        DrawSubGrid(3, 3, 3, 9, 3, 3, 6.5f, 44.7f, 10.1f, 36.6f, 0, 1, 0, 0);
        DrawSubGrid(6, 3, 3, 9, 3, 3, 10.1f, 45.6f, 17.3f, 37.5f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049d7c0
void CMapGrid::DrawPart_49d7c0()
{
    DrawGridLine(17.3f, 45.6f, 28.1f, 45.6f);
    GridLineTo(28.1f, 37.5f);
    GridLineTo(17.3f, 37.5f);
    GridLineTo(17.3f, 45.6f);
    if (m_24) {
        DrawSubGrid(9, 3, 3, 9, 3, 3, 17.3f, 45.6f, 28.1f, 37.5f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049d8e0
void CMapGrid::DrawPart_49d8e0()
{
    DrawGridLine(10.1f, 37.5f, 17.3f, 37.5f);
    GridLineTo(17.3f, 29.4f);
    GridLineTo(6.5f, 29.4f);
    GridLineTo(6.5f, 36.6f);
    GridLineTo(10.1f, 36.6f);
    GridLineTo(10.1f, 37.5f);
    if (m_24) {
        DrawSubGrid(3, 3, 3, 8, 3, 2, 6.5f, 36.6f, 10.1f, 29.4f, 0, 1, 0, 0);
        DrawSubGrid(6, 3, 3, 9, 3, 3, 10.1f, 37.5f, 17.3f, 29.4f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049dab0
void CMapGrid::DrawPart_49dab0()
{
    DrawGridLine(17.3f, 37.5f, 28.1f, 37.5f);
    GridLineTo(28.1f, 29.4f);
    GridLineTo(17.3f, 29.4f);
    GridLineTo(17.3f, 37.5f);
    if (m_24) {
        DrawSubGrid(9, 3, 3, 9, 3, 3, 17.3f, 37.5f, 28.1f, 29.4f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049dbd0
void CMapGrid::DrawPart_49dbd0()
{
    DrawGridLine(-11.5f, 51.0f, 3.5f, 51.0f);
    GridLineTo(3.5f, 50.1f);
    GridLineTo(2.0f, 50.1f);
    GridLineTo(2.0f, 49.2f);
    GridLineTo(0.5f, 49.2f);
    GridLineTo(0.5f, 48.3f);
    GridLineTo(-1.0f, 48.3f);
    GridLineTo(-1.0f, 45.6f);
    GridLineTo(-0.7f, 45.6f);
    GridLineTo(-0.7f, 42.9f);
    GridLineTo(-11.5f, 42.9f);
    GridLineTo(-11.5f, 51.0f);
    if (m_24) {
        DrawSubGrid(6, 3, 3, 3, 3, 3, -11.5f, 51.0f, -2.5f, 48.3f, 0, 1, 0, 1);
        DrawSubGrid(3, 3, 3, 3, 3, 3, -11.5f, 48.3f, -7.0f, 45.6f, 0, 1, 0, 1);
        DrawSubGrid(4, 2, 2, 3, 3, 3, -7.0f, 48.3f, -1.0f, 45.6f, 0, 1, 0, 1);
        DrawSubGrid(9, 3, 3, 3, 3, 3, -11.5f, 45.6f, -0.7f, 42.9f, 0, 0, 0, 0);
        m_color = m_colors[2];
        DrawGridLine(-1.0f, 51.0f, -1.0f, 48.3f);
        DrawGridLine(0.5f, 51.0f, 0.5f, 49.2f);
        DrawGridLine(2.0f, 51.0f, 2.0f, 50.1f);
        DrawGridLine(-2.5f, 50.1f, 2.0f, 50.1f);
        DrawGridLine(-2.5f, 49.2f, 0.5f, 49.2f);
        m_color = m_colors[1];
        DrawGridLine(-2.5f, 48.3f, -1.0f, 48.3f);
    }
}

// FUNCTION: SH3 0x0049e020
void CMapGrid::DrawPart_49e020()
{
    DrawGridLine(-69.5f, 59.1f, -53.5f, 59.1f);
    GridLineTo(-53.5f, 51.0f);
    GridLineTo(-67.0f, 51.0f);
    GridLineTo(-67.0f, 56.4f);
    GridLineTo(-69.5f, 56.4f);
    GridLineTo(-69.5f, 59.1f);
    if (m_24) {
        DrawSubGrid(9, 3, 3, 3, 3, 3, -69.5f, 59.1f, -53.5f, 56.4f, 0, 0, 0, 1);
        DrawSubGrid(9, 3, 3, 6, 3, 3, -67.0f, 56.4f, -53.5f, 51.0f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049e1f0
void CMapGrid::DrawPart_49e1f0()
{
    DrawGridLine(-53.5f, 59.1f, -37.2f, 59.1f);
    GridLineTo(-37.2f, 56.4f);
    GridLineTo(-4e+01f, 56.4f);
    GridLineTo(-4e+01f, 51.0f);
    GridLineTo(-53.5f, 51.0f);
    GridLineTo(-53.5f, 59.1f);
    if (m_24) {
        DrawSubGrid(9, 3, 3, 3, 3, 3, -53.5f, 59.1f, -37.2f, 56.4f, 0, 0, 0, 1);
        DrawSubGrid(9, 3, 3, 6, 3, 3, -53.5f, 56.4f, -4e+01f, 51.0f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049e3c0
void CMapGrid::DrawPart_49e3c0()
{
    DrawGridLine(-37.2f, 60.9f, -26.5f, 60.9f);
    GridLineTo(-26.5f, 51.0f);
    GridLineTo(-4e+01f, 51.0f);
    GridLineTo(-4e+01f, 56.4f);
    GridLineTo(-37.2f, 56.4f);
    GridLineTo(-37.2f, 60.9f);
    if (m_24) {
        DrawSubGrid(6, 2, 2, 5, 5, 5, -37.2f, 60.9f, -26.5f, 56.4f, 0, 0, 0, 1);
        DrawSubGrid(9, 3, 3, 6, 3, 3, -4e+01f, 56.4f, -26.5f, 51.0f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049e590
void CMapGrid::DrawPart_49e590()
{
    DrawGridLine(-26.5f, 60.9f, -15.5f, 60.9f);
    GridLineTo(-15.5f, 56.4f);
    GridLineTo(-16.0f, 56.4f);
    GridLineTo(-16.0f, 51.0f);
    GridLineTo(-26.5f, 51.0f);
    GridLineTo(-26.5f, 60.9f);
    if (m_24) {
        DrawSubGrid(6, 2, 2, 5, 5, 5, -26.5f, 60.9f, -15.5f, 56.4f, 0, 0, 0, 1);
        DrawSubGrid(4, 2, 2, 6, 3, 3, -26.5f, 56.4f, -20.5f, 51.0f, 0, 1, 0, 0);
        DrawSubGrid(3, 3, 3, 6, 3, 3, -20.5f, 56.4f, -16.0f, 51.0f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049e790
void CMapGrid::DrawPart_49e790()
{
    DrawGridLine(-15.5f, 60.9f, -5.0f, 60.9f);
    GridLineTo(-5.0f, 56.4f);
    GridLineTo(-4.0f, 56.4f);
    GridLineTo(-4.0f, 55.5f);
    GridLineTo(-2.5f, 55.5f);
    GridLineTo(-2.5f, 51.0f);
    GridLineTo(-16.0f, 51.0f);
    GridLineTo(-16.0f, 56.4f);
    GridLineTo(-15.5f, 56.4f);
    GridLineTo(-15.5f, 60.9f);
    if (m_24) {
        DrawSubGrid(6, 2, 2, 5, 5, 5, -15.5f, 60.9f, -5.0f, 56.4f, 0, 0, 0, 1);
        DrawSubGrid(8, 3, 3, 1, 1, 1, -16.0f, 56.4f, -4.0f, 55.5f, 0, 0, 1, 0);
        DrawSubGrid(9, 3, 3, 2, 2, 0, -16.0f, 55.5f, -2.5f, 53.7f, 0, 0, 1, 0);
        DrawSubGrid(9, 3, 3, 3, 3, 1, -16.0f, 53.7f, -2.5f, 51.0f, 0, 0, 1, 0);
    }
}

// FUNCTION: SH3 0x0049eac0
void CMapGrid::DrawPart_49eac0()
{
    DrawGridLine(-5.0f, 60.9f, 7.7f, 60.9f);
    GridLineTo(7.7f, 59.1f);
    GridLineTo(9.5f, 59.1f);
    GridLineTo(9.5f, 51.9f);
    GridLineTo(6.5f, 51.9f);
    GridLineTo(6.5f, 51.0f);
    GridLineTo(-2.5f, 51.0f);
    GridLineTo(-2.5f, 55.5f);
    GridLineTo(-4.0f, 55.5f);
    GridLineTo(-4.0f, 56.4f);
    GridLineTo(-5.0f, 56.4f);
    GridLineTo(-5.0f, 60.9f);
    if (m_24) {
        DrawSubGrid(2, 2, 2, 5, 5, 5, -5.0f, 60.9f, -1.37f, 56.4f, 0, 1, 0, 1);
        DrawSubGrid(5, 0, 0, 2, 2, 2, -1.37f, 60.9f, 7.7f, 59.1f, 0, 0, 0, 1);
        DrawSubGrid(6, 3, 3, 3, 3, 3, -1.37f, 59.1f, 9.5f, 56.4f, 0, 0, 0, 1);
        m_color = m_colors[2];
        DrawGridLine(-2.5f, 55.5f, -2.5f, 56.4f);
        DrawSubGrid(8, 3, 3, 5, 3, 3, -2.5f, 56.4f, 9.5f, 51.9f, 0, 0, 0, 1);
        DrawSubGrid(6, 3, 3, 1, 0, 0, -2.5f, 51.9f, 6.5f, 51.0f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049eec0
void CMapGrid::DrawPart_49eec0()
{
    DrawGridLine(7.7f, 60.9f, 23.9f, 60.9f);
    GridLineTo(23.9f, 56.4f);
    GridLineTo(21.5f, 56.4f);
    GridLineTo(21.5f, 53.7f);
    GridLineTo(17.0f, 53.7f);
    GridLineTo(17.0f, 52.8f);
    GridLineTo(9.5f, 52.8f);
    GridLineTo(9.5f, 59.1f);
    GridLineTo(7.7f, 59.1f);
    GridLineTo(7.7f, 60.9f);
    if (m_24) {
        DrawSubGrid(9, 4, 4, 2, 2, 2, 7.7f, 60.9f, 23.9f, 59.1f, 0, 0, 0, 1);
        DrawSubGrid(8, 3, 3, 3, 3, 3, 9.5f, 59.1f, 23.9f, 56.4f, 0, 0, 0, 1);
        m_color = m_colors[1];
        DrawGridLine(14.0f, 56.4f, 14.0f, 53.7f);
        GridLineTo(11.0f, 53.7f);
        GridLineTo(11.0f, 52.8f);
        DrawGridLine(17.0f, 56.4f, 17.0f, 53.7f);
        m_color = m_colors[2];
        DrawGridLine(11.0f, 56.4f, 11.0f, 53.7f);
        DrawGridLine(12.5f, 56.4f, 12.5f, 52.8f);
        DrawGridLine(14.0f, 53.7f, 14.0f, 52.8f);
        DrawGridLine(15.5f, 56.4f, 15.5f, 52.8f);
        DrawGridLine(18.5f, 56.4f, 18.5f, 53.7f);
        DrawGridLine(2e+01f, 56.4f, 2e+01f, 53.7f);
        DrawGridLine(9.5f, 55.5f, 21.5f, 55.5f);
        DrawGridLine(9.5f, 54.6f, 21.5f, 54.6f);
        DrawGridLine(9.5f, 53.7f, 17.0f, 53.7f);
    }
}

// FUNCTION: SH3 0x0049f340
void CMapGrid::DrawPart_49f340()
{
    DrawGridLine(-37.7f, 67.2f, -24.2f, 67.2f);
    GridLineTo(-24.2f, 60.9f);
    GridLineTo(-37.2f, 60.9f);
    GridLineTo(-37.2f, 59.1f);
    GridLineTo(-44.5f, 59.1f);
    GridLineTo(-44.5f, 66.3f);
    GridLineTo(-37.7f, 66.3f);
    GridLineTo(-37.7f, 67.2f);
    if (m_24) {
        DrawSubGrid(6, 3, 3, 1, 0, 0, -37.7f, 67.2f, -24.2f, 66.3f, 0, 0, 0, 1);
        DrawSubGrid(9, 3, 3, 6, 3, 3, -44.5f, 66.3f, -24.2f, 60.9f, 0, 0, 0, 0);
        DrawSubGrid(4, 0, 0, 2, 0, 0, -44.5f, 60.9f, -37.2f, 59.1f, 0, 0, 1, 0);
    }
}

// FUNCTION: SH3 0x0049f5c0
void CMapGrid::DrawPart_49f5c0()
{
    DrawGridLine(-24.2f, 67.2f, -4.0f, 67.2f);
    GridLineTo(-4.0f, 60.9f);
    GridLineTo(-24.2f, 60.9f);
    GridLineTo(-24.2f, 67.2f);
    if (m_24) {
        DrawSubGrid(9, 3, 3, 7, 3, 1, -24.2f, 67.2f, -4.0f, 60.9f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049f6e0
void CMapGrid::DrawPart_49f6e0()
{
    DrawGridLine(-4.0f, 67.2f, 16.2f, 67.2f);
    GridLineTo(16.2f, 60.9f);
    GridLineTo(-4.0f, 60.9f);
    GridLineTo(-4.0f, 67.2f);
    if (m_24) {
        DrawSubGrid(9, 3, 3, 7, 3, 1, -4.0f, 67.2f, 16.2f, 60.9f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049f800
void CMapGrid::DrawPart_49f800()
{
    DrawGridLine(16.2f, 67.2f, 36.45f, 67.2f);
    GridLineTo(36.45f, 60.9f);
    GridLineTo(16.2f, 60.9f);
    GridLineTo(16.2f, 67.2f);
    if (m_24) {
        DrawSubGrid(9, 3, 3, 7, 3, 1, 16.2f, 67.2f, 36.45f, 60.9f, 0, 0, 0, 0);
    }
}

// FUNCTION: SH3 0x0049f920
void CMapGrid::DrawSquareLabels(int row, int col)
{
    float step = (float)g_gridRowStep[row];
    DrawSubLabels9(col * step * 9.0f - g_gridRowTop[row], (double)(row + 1) * (9 * 0.9f) - 38.1f, step);
}

// The grid square name at a map position ("NO GRID" outside the grid): the band index is
// (y - (-38.1)) / 0.9; the regular bands go to AppendSubSquare, the northern / irregular ones to
// AppendSub_49ca80 / AppendSub_49cd30.  (Its callers outside this file are not reconstructed by
// name; Draw uses it for the label prefix.)
// FUNCTION: SH3 0x0049f980 (the AppendSubSquare arms as an if/else-if chain: cl merges them after the `n < 72` test)
char* CMapGrid::GetName(double x, double y)
{
    double lon = -x;
    char* name = m_name;
    strcpy(name, "NO GRID");
    if (y < g_gridLatMin || y > 67.0 || lon < -36.45f || lon > 101.0)
        return name;
    int n = (int)((y - g_gridLatMin) / 0.9f);
    // FITTED: the two AppendSubSquare arms are separate statements (cl merges the second into
    // the first, which then sits right after the `n < 72` test as in sh3.exe 0x49fa05).
    if (n < 72)
        AppendSubSquare(n, lon);
    else if (n < 81 && lon > 0.0 || n < 90 && lon > 24.5 || n > 89 && n < 99 && lon > 11.3)
        AppendSubSquare(n, lon);

    else if (n < 99)
        { STAB_RETV(n < 75, name) AppendSub_49ca80(n, lon); }   // UI-24: bands 72-74 read g_gridBandsA[-3..-1]; "NO GRID" as the original result
    else
        AppendSub_49cd30(n, lon);
    return name;
}

// Labels of the visible part of the grid, band by band (each band's latitude-like range is tested
// against the view y0..y1).
// FUNCTION: SH3 0x0049fa90
void CMapGrid::DrawNames(double x0, double y0, double x1, double y1)
{
    if (y0 > g_gridLatMin && y1 < 67.0 && x0 < 30.0 && x1 > -101.0) {
        if (y1 < -30.0) {
            DrawRowNames(0, (float)x0, (float)x1);
        }
        if ((y1 < -21.9) && (y0 > -30.0)) {
            DrawRowNames(1, (float)x0, (float)x1);
        }
        if ((y1 < -13.8) && (y0 > -21.9)) {
            DrawRowNames(2, (float)x0, (float)x1);
        }
        if ((y1 < -5.7) && (y0 > -13.8)) {
            DrawRowNames(3, (float)x0, (float)x1);
        }
        if ((y1 < 2.4) && (y0 > -5.7)) {
            DrawRowNames(4, (float)x0, (float)x1);
        }
        if ((y1 < 10.5) && (y0 > 2.4)) {
            DrawRowNames(5, (float)x0, (float)x1);
        }
        if ((y1 < 18.6) && (y0 > 10.5)) {
            DrawRowNames(6, (float)x0, (float)x1);
        }
        if ((y1 < 26.7) && (y0 > 18.6)) {
            DrawRowNames(7, (float)x0, (float)x1);
        }
        if ((y1 < 34.8) && (y0 > 26.7)) {
            DrawRowNames(8, (float)x0, (float)x1);
        }
        if ((y1 < 42.9) && (y0 > 34.8)) {
            DrawRowNames(9, (float)x0, (float)x1);
        }
        if ((y1 < 46.0) && (y0 > 29.0)) {
            g_pGridText("CF", -20.0f, 39.0f);
            g_pGridText("CG", -9.0f, 39.0f);
            g_pGridText("CH", 2.5f, 40.0f);
            g_pGridText("CJ", 12.0f, 41.5f);
            g_pGridText("CN", 12.0f, 33.5f);
            g_pGridText("CK", 23.0f, 41.5f);
            g_pGridText("CO", 23.0f, 33.5f);
        }
        if ((y1 < 51.0) && (y0 > 42.9)) {
            DrawRowNames(10, (float)x0, (float)x1);
        }
        if ((y1 < 54.0) && (y0 > 43.0)) {
            g_pGridText("BF", -6.0f, 47.0f);
            g_pGridText("BG", 3.0f, 47.0f);
            g_pGridText("BH", 15.0f, 49.5f);
        }
        if ((y1 < 60.9f) && (y0 > 51.0)) {
            g_pGridText("AH", -59.0f, 55.0f);
            g_pGridText("AJ", -46.5f, 55.0f);
            g_pGridText("AK", -32.0f, 56.5f);
            g_pGridText("AL", -20.0f, 56.5f);
            g_pGridText("AM", -9.0f, 56.5f);
            g_pGridText("AN", 3.0f, 56.5f);
            g_pGridText("AO", 16.0f, 56.5f);
        }
        if (y0 > 60.9f) {
            g_pGridText("AD", -34.0f, 64.0f);
            g_pGridText("AE", -14.0f, 64.0f);
            g_pGridText("AF", 6.0f, 64.0f);
            g_pGridText("AG", 23.0f, 64.0f);
        }
        for (int row = 0; row < 11; row++) {
            for (int i = 0; i < g_gridRowCount[row]; i++) {
                if (m_prefix[0] == g_gridNames[row * 14 + i][0] && m_prefix[1] == g_gridNames[row * 14 + i][1]) {
                    DrawSquareLabels(row, i);
                    return;
                }
            }
        }
        switch (GetSquareIndex(m_prefix)) {
        case 1:
            DrawLabels_49c270();
            return;
        case 2:
            DrawLabels_49be60(-24.2f, 67.2f, 2.25f);
            return;
        case 3:
            DrawLabels_49be60(-4.0f, 67.2f, 2.25f);
            return;
        case 4:
            DrawLabels_49be60(16.2f, 67.2f, 2.25f);
            return;
        case 5:
            DrawLabels_49bc00(-69.5f, 59.1f, 1.8f);
            DrawLabels_49bcb0(-67.0f, 56.4f, 1.5f);
            return;
        case 6:
            DrawLabels_49bc00(-53.5f, 59.1f, 1.8f);
            DrawLabels_49bcb0(-53.5f, 56.4f, 1.5f);
            return;
        case 7:
            DrawLabels_49bd80(-37.2f, 60.9f, 1.8f);
            DrawLabels_49bcb0(-40.0f, 56.4f, 1.5f);
            return;
        case 8:
            DrawLabels_49bd80(-26.5f, 60.9f, 1.8f);
            DrawLabels_49bf30(-26.5f, 56.4f, 1.5f, 4, 2, 3);
            DrawLabels_49bf30(-23.5f, 56.4f, 1.5f, 5, 2, 3);
            DrawLabels_49bf30(-20.5f, 56.4f, 1.5f, 6, 3, 3);
            DrawLabels_49bf30(-26.5f, 53.7f, 1.5f, 7, 2, 3);
            DrawLabels_49bf30(-23.5f, 53.7f, 1.5f, 8, 2, 3);
            DrawLabels_49bf30(-20.5f, 53.7f, 1.5f, 9, 3, 3);
            return;
        case 9:
            DrawLabels_49c3d0();
            return;
        case 10:
            DrawLabels_49c530();
            return;
        case 0xb:
            DrawLabels_49c650();
            return;
        case 0x11:
            DrawLabels_49c810();
            return;
        case 0x19:
            DrawLabels_49bf30(-22.3f, 42.9f, 1.2f, 2, 3, 3);
            DrawLabels_49bf30(-18.7f, 42.9f, 1.2f, 3, 3, 3);
            DrawLabels_49bf30(-22.3f, 40.2f, 1.2f, 5, 3, 3);
            DrawLabels_49bf30(-18.7f, 40.2f, 1.2f, 6, 3, 3);
            DrawLabels_49bf30(-22.3f, 37.5f, 1.2f, 8, 3, 3);
            DrawLabels_49bf30(-18.7f, 37.5f, 1.2f, 9, 3, 3);
            DrawLabels_49c9c0(-24.7f, 42.9f, 1.2f, 1);
            DrawLabels_49c9c0(-24.7f, 40.2f, 1.2f, 4);
            DrawLabels_49c9c0(-24.7f, 37.5f, 1.2f, 7);
            return;
        case 0x1a:
            DrawSubLabels9(-15.1f, 42.9f, 1.2f);
            return;
        case 0x1b:
            DrawLabels_49bf30(-4.3f, 42.9f, 1.2f, 1, 3, 3);
            DrawLabels_49bf30(-0.7f, 42.9f, 1.2f, 2, 3, 3);
            DrawLabels_49bf30(2.9f, 43.8f, 1.2f, 3, 3, 3);
            DrawLabels_49bf30(-4.3f, 40.2f, 1.2f, 4, 3, 3);
            DrawLabels_49bf30(-0.7f, 40.2f, 1.2f, 5, 3, 3);
            DrawLabels_49bf30(2.9f, 41.1f, 1.2f, 6, 3, 3);
            DrawLabels_49bf30(-4.3f, 37.5f, 1.2f, 7, 3, 3);
            DrawLabels_49bf30(-0.7f, 37.5f, 1.2f, 8, 3, 3);
            DrawLabels_49bf30(2.9f, 38.4f, 1.2f, 9, 3, 3);
            return;
        case 0x1c:
            DrawLabels_49bf30(6.5f, 44.7f, 1.2f, 1, 3, 3);
            DrawLabels_49bf30(10.1f, 45.6f, 1.2f, 2, 3, 3);
            DrawLabels_49bf30(13.7f, 45.6f, 1.2f, 3, 3, 3);
            DrawLabels_49bf30(6.5f, 42.0f, 1.2f, 4, 3, 3);
            DrawLabels_49bf30(10.1f, 42.9f, 1.2f, 5, 3, 3);
            DrawLabels_49bf30(13.7f, 42.9f, 1.2f, 6, 3, 3);
            DrawLabels_49bf30(6.5f, 39.3f, 1.2f, 7, 3, 3);
            DrawLabels_49bf30(10.1f, 40.2f, 1.2f, 8, 3, 3);
            DrawLabels_49bf30(13.7f, 40.2f, 1.2f, 9, 3, 3);
            return;
        case 0x1d:
            DrawSubLabels9(17.3f, 45.6f, 1.2f);
            return;
        case 0x1e:
            DrawLabels_49bf30(10.1f, 37.5f, 1.2f, 2, 3, 3);
            DrawLabels_49bf30(13.7f, 37.5f, 1.2f, 3, 3, 3);
            DrawLabels_49bf30(6.5f, 34.8f, 1.2f, 4, 3, 3);
            DrawLabels_49bf30(10.1f, 34.8f, 1.2f, 5, 3, 3);
            DrawLabels_49bf30(13.7f, 34.8f, 1.2f, 6, 3, 3);
            DrawLabels_49bf30(6.5f, 32.1f, 1.2f, 7, 3, 3);
            DrawLabels_49bf30(10.1f, 32.1f, 1.2f, 8, 3, 3);
            DrawLabels_49bf30(13.7f, 32.1f, 1.2f, 9, 3, 3);
            return;
        case 0x1f:
            DrawSubLabels9(17.3f, 37.5f, 1.2f);
        }
    }
}

// 0x4a0000 is not a function: it is the row loop / switch head inside DrawNames 0x49fa90.

// FUNCTION: SH3 0x004a0700
void CMapGrid::DrawRow9(double xmin, double xmax)
{
    DrawRow(9, 5, 34.8f, 42.9f, (float)xmin, (float)xmax);
    if (xmin < -15.1f && xmax > -24.7f)
        DrawPart_49d200();
    if (xmin < -4.1f && xmax > -15.1f)
        DrawSquare(-15.1f, 42.9f, -4.3f, 34.8f);
}

// FUNCTION: SH3 0x004a07a0
void CMapGrid::DrawRow10(double xmin, double xmax)
{
    DrawRow(10, 5, 42.9f, 51.0f, (float)xmin, (float)xmax);
    if (xmin < 3.7f && xmax > -11.3f)
        DrawPart_49dbd0();
    if (xmin < 11.3f && xmax > -0.8f)
        DrawPart_49b110();
}

// FUNCTION: SH3 0x004a0820
void CMapGrid::DrawRegion_4a0820(double xmin, double xmax)
{
    if (xmin < -26.5 && xmax > -40.0)
        DrawPart_49e3c0();
    if (xmin < -15.5 && xmax > -26.5)
        DrawPart_49e590();
    if (xmin < -2.5 && xmax > -16.0)
        DrawPart_49e790();
    if (xmin < 9.5 && xmax > -5.0)
        DrawPart_49eac0();
    if (xmin < 30.0 && xmax > 7.7f)
        DrawPart_49eec0();
}

// FUNCTION: SH3 0x004a0900
void CMapGrid::DrawRegion_4a0900(double xmin, double xmax)
{
    if (xmin < -4.0 && xmax > -24.2f)
        DrawPart_49f5c0();
    if (xmin < 16.2f && xmax > -4.0)
        DrawPart_49f6e0();
    if (xmin < 36.45f && xmax > 16.2f)
        DrawPart_49f800();
}

// The grid lines of the visible part, band by band (bands of 8.1 units from -38.1 up to 51, then the
// northern regions), between BeginLines / EndLines of the camera.
// FUNCTION: SH3 0x004a0980
void CMapGrid::DrawGrid(double x0, double y0, double x1, double y1)
{
  if ((((y0 > g_gridLatMin) && (y1 < 67.0)) && (x0 < 36.45)) &&
     (x1 > -101.0)) {
    g_pGridCam->BeginLines(true);
    m_color = m_colors[0];
    if ((y1 < -30.0) && (y0 > -38.1)) {
      DrawRow0(x0, x1);
    }
    if ((y1 < -21.9) && (y0 > -30.0)) {
      DrawRow1(x0, x1);
    }
    if ((y1 < -13.8) && (y0 > -21.9)) {
      DrawRow2(x0, x1);
    }
    if ((y1 < -5.7) && (y0 > -13.8)) {
      DrawRow3(x0, x1);
    }
    if ((y1 < 2.4) && (y0 > -5.7)) {
      DrawRow4(x0, x1);
    }
    if ((y1 < 10.5) && (y0 > 2.4)) {
      DrawRow5(x0, x1);
    }
    if ((y1 < 18.6) && (y0 > 10.5)) {
      DrawRow6(x0, x1);
    }
    if ((y1 < 26.7) && (y0 > 18.6)) {
      DrawRow7(x0, x1);
    }
    if ((y1 < 34.8) && (y0 > 26.7)) {
      DrawRow8(x0, x1);
      if (x1 > 6.5) {
        DrawPart_49d8e0();
      }
      if (x1 > 17.5) {
        DrawPart_49dab0();
      }
    }
    if ((y1 < 42.9) && (y0 > 34.8)) {
      DrawRow9(x0, x1);
      if (x1 > -4.3) {
        DrawPart_49d320();
      }
      if (x1 > 6.5) {
        DrawPart_49d570();
        DrawPart_49d8e0();
      }
      if (x1 > 17.5) {
        DrawPart_49d7c0();
        DrawPart_49dab0();
      }
    }
    if ((y1 < 51.0) && (y0 > 42.9)) {
      DrawRow10(x0, x1);
      if (x1 > 6.5) {
        DrawPart_49d570();
        DrawPart_49b5f0();
      }
      if (x1 > 17.5) {
        DrawPart_49d7c0();
      }
    }
    if (y0 > 51.0) {
      if (y1 < 59.1) {
        if (x0 < -53.5) {
          DrawPart_49e020();
        }
        if ((x0 < -40.0) && (x1 > -53.5)) {
          DrawPart_49e1f0();
        }
      }
      if (y1 < 60.9) {
        DrawRegion_4a0820(x0, x1);
        if (x1 > 6.5) {
          DrawPart_49b5f0();
        }
        if ((y0 > 59.1) && (x0 < -40.0)) {
          DrawPart_49f340();
        }
      }
    }
    if (y0 > 60.9) {
      DrawRegion_4a0900(x0, x1);
      if (x0 < -24.2) {
        DrawPart_49f340();
      }
    }
    g_pGridCam->EndLines();
  }
}

// Entry point: draws the grid for the view x0..x1 / y0..y1 with pixel = coord * scale + off.  At a
// zoom of 24 px per unit or more the sub-square labels get the large square's letters (of the view
// centre).  With `fp' the lines go into that bitmap file instead (levels selected by flags 1 / 2 / 4).
// flags: 0x10 large square names, 0x20 sub-square numbers, 0x40 prefixed sub-square labels.  The
// tests `flags & 1 | 6' and `flags & 0x10 | 0x60' are always true (operator precedence) -- as in
// sh3.exe, so the grid and the names are always drawn.
// FUNCTION: SH3 0x004a0e60
void CMapGrid::Draw(sCamera* cam, float x0, float y0, float x1, float y1, float offX, float offY,
                    float scaleX, float scaleY, int flags, FILE* fp)
{ CP_TYCHO_GRID_COLORS(m_colors)
    g_pGridCam = cam;
    if (!cam)
        return;
    g_gridOffX = offX;
    g_gridOffY = offY;
    g_gridScaleX = scaleX;
    g_gridScaleY = scaleY;
    if (!(scaleX >= 24.0f) && !(scaleY >= 24.0f)) {
        char* prefix = "";
        m_prefix[0] = 0;   // FITTED (= prefix[0]): the name table points at this empty literal too, so cl would load byte 0 (sh3.exe 0x4a0ec0 stores 0, then loads byte 1)
        m_prefix[1] = prefix[1];
    } else {
        char* prefix = GetName((x0 + x1) * 0.5f, (y0 + y1) * 0.5f);
        m_prefix[0] = prefix[0];
        m_prefix[1] = prefix[1];
    }
    unsigned int c0 = m_colors[0];
    unsigned int c1 = m_colors[1];
    unsigned int c2 = m_colors[2];
    if (fp) {
        g_pGridFile = fp;
        g_pGridMoveTo = BmpMoveTo;
        g_pGridLineTo = BmpLineTo;
        g_gridBmpW = (int)((x1 - x0) * scaleX);
        g_gridBmpH = (int)((y0 - y1) * scaleY);
        m_colors[0] = (flags & 1) ? 0xff : 0;
        m_colors[1] = (flags & 2) ? 0xff : 0;
        m_colors[2] = (flags & 4) ? 0xff : 0;
    }
    g_pGridText = (flags & 0x10) ? DrawGridLabel : NoGridText;
    g_pGridLabel = (flags & 0x20) ? DrawGridLabel2 : NoGridText;
    if (flags & 0x40) {
        g_pGridText = NoGridText;
        g_pGridLabel = DrawSquareLabel;
    }
    if (flags & 1 | 6)
        DrawGrid(x0, y0, x1, y1);
    if (flags & 0x10 | 0x60)
        DrawNames(x0, y0, x1, y1);
    if (fp) {
        g_pGridMoveTo = CamMoveTo;
        g_pGridLineTo = CamLineTo;
        g_pGridFile = 0;
        m_colors[0] = c0;
        m_colors[1] = c1;
        m_colors[2] = c2;
    }
}

// The TU's .bss (0x5543bc-0x5543dc, all of this object's range), in address order: zero-initialised
// definitions keep their definition order (docs/cl-data-order.md, second group).  fableL2: no object
// defined them (8 of the link's absolute fillers).
FILE* g_pGridFile = 0;          // 0x5543bc
sCamera* g_pGridCam = 0;        // 0x5543c0
float g_gridOffX = 0;           // 0x5543c4
float g_gridOffY = 0;           // 0x5543c8
int g_gridBmpW = 0;             // 0x5543cc
int g_gridBmpH = 0;             // 0x5543d0
int g_gridPenX = 0;             // 0x5543d4
int g_gridPenY = 0;             // 0x5543d8
// ---------------------------------------------------------------- the grid tables
// MapGrid.obj's plain .rdata 0x527070-0x528928 in address order (= definition order; sh3exe-link.md, fableL3).  Values read
// from sh3.exe (float literals: every double of the tables is a widened float).  g_gridRowTop (.data 0x53d018, behind
// g_MapGrid) stays extern: see its declaration.
extern const SGridBand g_gridBandsA[24][8] = {        // 0x527070
    { {-6.5f, 30}, {-17.5f, 31}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {-6.5f, 30}, {-17.5f, 31}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {-6.5f, 30}, {-17.5f, 31}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {-6.5f, 30}, {-17.5f, 31}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {-6.5f, 30}, {-17.5f, 31}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {-6.5f, 30}, {-17.5f, 31}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {24.7f, 25}, {15.1f, 26}, {4.3f, 27}, {-2.8f, 0}, {-6.5f, 30}, {-17.5f, 31}, {-28.3f, 0}, {0.0f, 0} },
    { {24.7f, 25}, {15.1f, 26}, {4.3f, 27}, {-6.5f, 30}, {-17.5f, 31}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {24.7f, 25}, {15.1f, 26}, {4.3f, 27}, {-6.5f, 28}, {-10.0f, 30}, {-17.5f, 31}, {-28.3f, 0}, {0.0f, 0} },
    { {24.7f, 25}, {15.1f, 26}, {4.3f, 27}, {-6.5f, 28}, {-17.5f, 29}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {24.7f, 25}, {15.1f, 26}, {4.3f, 27}, {-6.5f, 28}, {-17.5f, 29}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {24.7f, 25}, {15.1f, 26}, {4.3f, 27}, {-6.5f, 28}, {-17.5f, 29}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {24.7f, 25}, {15.1f, 26}, {4.3f, 27}, {-6.5f, 28}, {-17.5f, 29}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {24.7f, 25}, {15.1f, 26}, {4.3f, 27}, {-6.5f, 28}, {-17.5f, 29}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {24.7f, 25}, {15.1f, 26}, {4.3f, 27}, {-6.5f, 28}, {-17.5f, 29}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {11.5f, 17}, {0.7f, 18}, {-3.0f, 27}, {-6.5f, 28}, {-17.5f, 29}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {11.5f, 17}, {0.7f, 18}, {-6.5f, 28}, {-17.5f, 29}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {11.5f, 17}, {0.7f, 18}, {-10.5f, 28}, {-17.5f, 29}, {-28.3f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {11.5f, 17}, {1.0f, 18}, {-11.3f, 19}, {-30.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {11.5f, 17}, {1.0f, 18}, {-11.3f, 19}, {-30.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {11.5f, 17}, {1.0f, 18}, {-6.5f, 19}, {-30.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {11.5f, 17}, {-0.5f, 18}, {-6.5f, 19}, {-30.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {11.5f, 17}, {-2.0f, 18}, {-6.5f, 19}, {-30.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {11.5f, 17}, {-3.5f, 18}, {-6.5f, 19}, {-30.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
};
extern const SGridBand g_gridBandsB[18][9] = {        // 0x527c70
    { {67.0f, 5}, {53.5f, 6}, {40.0f, 7}, {26.5f, 8}, {16.0f, 9}, {2.5f, 10}, {-6.5f, 19}, {-30.0f, 0}, {0.0f, 0} },
    { {67.0f, 5}, {53.5f, 6}, {40.0f, 7}, {26.5f, 8}, {16.0f, 9}, {2.5f, 10}, {-9.5f, 19}, {-30.0f, 0}, {0.0f, 0} },
    { {67.0f, 5}, {53.5f, 6}, {40.0f, 7}, {26.5f, 8}, {16.0f, 9}, {2.5f, 10}, {-9.5f, 11}, {-17.0f, 19}, {-30.0f, 0} },
    { {67.0f, 5}, {53.5f, 6}, {40.0f, 7}, {26.5f, 8}, {16.0f, 9}, {2.5f, 10}, {-9.5f, 11}, {-30.0f, 0}, {0.0f, 0} },
    { {67.0f, 5}, {53.5f, 6}, {40.0f, 7}, {26.5f, 8}, {16.0f, 9}, {2.5f, 10}, {-9.5f, 11}, {-30.0f, 0}, {0.0f, 0} },
    { {67.0f, 5}, {53.5f, 6}, {40.0f, 7}, {26.5f, 8}, {16.0f, 9}, {4.0f, 10}, {-9.5f, 11}, {-30.0f, 0}, {0.0f, 0} },
    { {69.5f, 5}, {53.5f, 6}, {37.2f, 7}, {26.5f, 8}, {15.5f, 9}, {5.0f, 10}, {-9.5f, 11}, {-30.0f, 0}, {0.0f, 0} },
    { {69.5f, 5}, {53.5f, 6}, {37.2f, 7}, {26.5f, 8}, {15.5f, 9}, {5.0f, 10}, {-9.5f, 11}, {-30.0f, 0}, {0.0f, 0} },
    { {69.5f, 5}, {53.5f, 6}, {37.2f, 7}, {26.5f, 8}, {15.5f, 9}, {5.0f, 10}, {-9.5f, 11}, {-30.0f, 0}, {0.0f, 0} },
    { {44.5f, 1}, {37.2f, 7}, {26.5f, 8}, {15.5f, 9}, {5.0f, 10}, {-7.7f, 11}, {-30.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {44.5f, 1}, {37.2f, 7}, {26.5f, 8}, {15.5f, 9}, {5.0f, 10}, {-7.7f, 11}, {-30.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {44.5f, 1}, {24.2f, 2}, {4.0f, 3}, {-16.2f, 4}, {-36.45f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {44.5f, 1}, {24.2f, 2}, {4.0f, 3}, {-16.2f, 4}, {-36.45f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {44.5f, 1}, {24.2f, 2}, {4.0f, 3}, {-16.2f, 4}, {-36.45f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {44.5f, 1}, {24.2f, 2}, {4.0f, 3}, {-16.2f, 4}, {-36.45f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {44.5f, 1}, {24.2f, 2}, {4.0f, 3}, {-16.2f, 4}, {-36.45f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {44.5f, 1}, {24.2f, 2}, {4.0f, 3}, {-16.2f, 4}, {-36.45f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
    { {37.7f, 1}, {24.2f, 2}, {4.0f, 3}, {-16.2f, 4}, {-36.45f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0}, {0.0f, 0} },
};
extern const double g_528690[1] = { 0.9f };    // 0x528690  (most likely g_gridRowStep[-1]: the table starts here and the code indexes from 1)
extern const double g_gridRowStep[13] = { 1.2f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 1.2f, 1.2f, 1.5f, 1.8f, 2.25f }; extern const double g_gridLatMin = -38.1f;    // 0x528698; 0x528700: the grid's southern edge, which GetName / DrawNames / DrawGrid read (rdataA: was the table's 14th element and a literal -38.1f in the code, a second copy of the constant)
extern const int g_gridRowCount[12] = { 8, 9, 7, 7, 8, 14, 11, 11, 9, 5, 5, 9 };    // 0x528708
extern const int g_sub8[10] = { 11, 12, 13, 21, 22, 23, 31, 32, 33, 9 };    // 0x528738
extern const int g_sub7[10] = { 14, 15, 16, 24, 25, 26, 34, 35, 36, 9 };    // 0x528760
extern const int g_sub6[10] = { 17, 18, 19, 27, 28, 29, 37, 38, 39, 9 };    // 0x528788
extern const int g_sub5[10] = { 41, 42, 43, 51, 52, 53, 61, 62, 63, 9 };    // 0x5287b0
extern const int g_sub4[10] = { 44, 45, 46, 54, 55, 56, 64, 65, 66, 9 };    // 0x5287d8
extern const int g_sub3[10] = { 47, 48, 49, 57, 58, 59, 67, 68, 69, 9 };    // 0x528800
extern const int g_sub2[10] = { 71, 72, 73, 81, 82, 83, 91, 92, 93, 9 };    // 0x528828
extern const int g_sub1[10] = { 74, 75, 76, 84, 85, 86, 94, 95, 96, 9 };    // 0x528850
extern const int g_sub0[10] = { 77, 78, 79, 87, 88, 89, 97, 98, 99, 6 };    // 0x528878
extern const int g_t5288a0[7] = { 11, 12, 21, 22, 31, 32, 6 };    // 0x5288a0
extern const int g_t5288bc[7] = { 13, 14, 23, 24, 33, 34, 6 };    // 0x5288bc
extern const int g_t5288d8[7] = { 15, 16, 25, 26, 35, 36, 6 };    // 0x5288d8
extern const int g_t5288f4[7] = { 17, 18, 27, 28, 37, 38, 6 };    // 0x5288f4
extern const int g_t528910[6] = { 19, 1, 29, 2, 39, 3 };    // 0x528910
