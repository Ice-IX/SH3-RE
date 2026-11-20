// TerHeights.h (name invented) - the quantised terrain heights: the table and its quantiser.
// Part of sh3.exe (game library).  Terrain tiles store one byte per height sample; the byte
// indexes s_heights (metres, non-linear: 48 steps from -1500 m to -16 m below sea level, then
// 208 steps from 4 m to 8000 m, finest near the coast).  Heights between -16 m and 4 m cannot be
// represented: sea level falls between entries 47 and 48.
//
// sh3.exe has the 1024-byte table twice: 0x530ac0, the head of TerUtils.obj's plain .rdata (its
// code decodes and encodes with it), and 0x5314f0 in Terrain.obj's .rdata, behind the shader
// strings of its .data and with no reference from any code.  So the table is a static const of a
// header both files include, together with an inline that uses it: cl writes a static const table
// into an object as soon as an inline function that names it is parsed, used or not (measured:
// the table alone is not emitted, table + quantiser is).  TerrainMaps.obj and Env.obj have no
// copy, so it is not TerUtils.h (they include that).  The definitions were TerUtils.cpp's.
#ifndef TERHEIGHTS_H
#define TERHEIGHTS_H

// height in metres of every quantised height byte
static const float s_heights[256] =
{
    -1500.0f, -448.0f, -416.0f, -384.0f, -352.0f, -320.0f, -288.0f, -256.0f,
    -234.0f, -220.0f, -211.0f, -202.0f, -193.0f, -184.0f, -175.0f, -166.0f,
    -157.0f, -148.0f, -137.0f, -128.0f, -120.0f, -111.0f, -104.0f, -97.0f,
    -90.0f, -85.0f, -80.0f, -76.0f, -72.0f, -68.0f, -64.0f, -60.0f,
    -56.0f, -52.0f, -48.0f, -44.0f, -40.0f, -37.0f, -34.0f, -31.0f,
    -28.0f, -26.0f, -24.0f, -22.0f, -20.0f, -18.0f, -17.0f, -16.0f,
    4.0f, 5.0f, 6.0f, 8.0f, 10.0f, 12.0f, 14.0f, 15.0f,
    16.0f, 18.0f, 20.0f, 22.0f, 24.0f, 26.0f, 28.0f, 30.0f,
    32.0f, 34.0f, 36.0f, 38.0f, 40.0f, 42.0f, 44.0f, 46.0f,
    48.0f, 50.0f, 52.0f, 54.0f, 56.0f, 58.0f, 60.0f, 62.0f,
    64.0f, 68.0f, 72.0f, 76.0f, 80.0f, 84.0f, 88.0f, 92.0f,
    96.0f, 100.0f, 104.0f, 108.0f, 112.0f, 116.0f, 120.0f, 124.0f,
    128.0f, 132.0f, 136.0f, 140.0f, 144.0f, 148.0f, 152.0f, 156.0f,
    160.0f, 164.0f, 168.0f, 172.0f, 176.0f, 180.0f, 184.0f, 188.0f,
    192.0f, 200.0f, 208.0f, 216.0f, 224.0f, 232.0f, 240.0f, 248.0f,
    256.0f, 264.0f, 272.0f, 280.0f, 288.0f, 296.0f, 304.0f, 312.0f,
    320.0f, 328.0f, 336.0f, 344.0f, 352.0f, 360.0f, 368.0f, 376.0f,
    384.0f, 392.0f, 400.0f, 408.0f, 416.0f, 424.0f, 432.0f, 440.0f,
    448.0f, 464.0f, 480.0f, 496.0f, 512.0f, 528.0f, 544.0f, 560.0f,
    576.0f, 592.0f, 608.0f, 624.0f, 640.0f, 656.0f, 672.0f, 688.0f,
    704.0f, 720.0f, 736.0f, 752.0f, 768.0f, 784.0f, 800.0f, 816.0f,
    832.0f, 848.0f, 864.0f, 880.0f, 896.0f, 912.0f, 928.0f, 944.0f,
    960.0f, 992.0f, 1024.0f, 1056.0f, 1088.0f, 1120.0f, 1152.0f, 1184.0f,
    1216.0f, 1248.0f, 1280.0f, 1312.0f, 1344.0f, 1376.0f, 1408.0f, 1440.0f,
    1472.0f, 1504.0f, 1536.0f, 1568.0f, 1600.0f, 1632.0f, 1664.0f, 1696.0f,
    1728.0f, 1760.0f, 1792.0f, 1824.0f, 1856.0f, 1888.0f, 1920.0f, 1952.0f,
    1984.0f, 2048.0f, 2112.0f, 2176.0f, 2240.0f, 2304.0f, 2368.0f, 2432.0f,
    2496.0f, 2560.0f, 2624.0f, 2688.0f, 2752.0f, 2816.0f, 2880.0f, 2944.0f,
    3008.0f, 3072.0f, 3136.0f, 3200.0f, 3264.0f, 3392.0f, 3584.0f, 3712.0f,
    3840.0f, 3968.0f, 4032.0f, 4160.0f, 4288.0f, 4416.0f, 4544.0f, 4762.0f,
    4800.0f, 5184.0f, 5412.0f, 5668.0f, 5846.0f, 6080.0f, 6208.0f, 6436.0f,
    6664.0f, 6892.0f, 7020.0f, 7276.0f, 7404.0f, 7632.0f, 7888.0f, 8000.0f
};

#define HEIGHT_MIN      (-1500.0f)
#define HEIGHT_MAX      8000.0f
#define HEIGHT_SEA_IDX  48          // first entry above sea level

// quantise a height in metres to the nearest s_heights entry at or above it
static __forceinline unsigned char QuantizeHeight(float v)
{
    if (v <= HEIGHT_MIN)
        return 0;
    if (v >= HEIGHT_MAX)
        return 0xFF;
    const float *t;
    int cnt;
    if (v <= 0.0f)
    {
        t = s_heights;
        cnt = HEIGHT_SEA_IDX - 1;
    }
    else
    {
        t = s_heights + HEIGHT_SEA_IDX;
        cnt = 256 - HEIGHT_SEA_IDX - 1;
    }
    do
    {
        int half = (cnt - 1) / 2;
        if (v <= t[half])
            cnt = half + 1;
        else
        {
            t += half + 1;
            cnt -= half + 1;
        }
    } while (cnt > 1);
    return (unsigned char)(t - s_heights);
}

#endif
