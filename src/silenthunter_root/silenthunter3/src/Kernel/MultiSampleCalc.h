// MultiSampleCalc.h - the pure decisions of the functional Kernel.dll's multisample antialiasing
// (MultiSample.cpp; design: docs/modernization/RESOLUTION_DESIGN.md "Antialiasing").  No Direct3D,
// Windows or CRT dependency: src/tests/Kernel/test_ms_select.cpp includes this header alone.
#ifndef KERNEL_MULTISAMPLECALC_H
#define KERNEL_MULTISAMPLECALC_H

namespace ms
{
    enum { kMaxSamples = 16 };      // D3DMULTISAMPLE_16_SAMPLES

    // SetMultiSampling's sample count: 0 or 1 (and anything below) = off, 2..16 as given, more = 16.
    // (D3DMULTISAMPLE_NONMASKABLE, 1, is never requested.)
    inline int NormalizeRequest(int samples)
    {
        return samples < 2 ? 0 : samples > kMaxSamples ? kMaxSamples : samples;
    }

    // The highest count n with 2 <= n <= requested for which supported(n, ctx) holds (the device check
    // of the back-buffer format AND the depth-stencil format); 0 if there is none.  `below` > 0 limits
    // the search to counts below it (the next try after a count whose surfaces could not be created).
    inline int PickSamples(int requested, int below, bool (*supported)(int n, void* ctx), void* ctx)
    {
        int n = NormalizeRequest(requested);
        if (below > 0 && n >= below)
            n = below - 1;
        for (; n >= 2; n--)
            if (supported(n, ctx))
                return n;
        return 0;
    }

    // The quality level for a count: the requested one, at most the last level both formats offer
    // (CheckDeviceMultiSampleType's quality-level counts; a count of 0 or 1 gives level 0).
    inline int PickQuality(int requested, unsigned long levelsTarget, unsigned long levelsDepth)
    {
        unsigned long levels = levelsTarget < levelsDepth ? levelsTarget : levelsDepth;
        int last = levels > 1 ? (int)(levels - 1) : 0;
        return requested < 0 ? 0 : requested > last ? last : requested;
    }

    // Occlusion queries on a multisampled target: some drivers count samples, others pixels.  The
    // calibration draws `pixels` pixels into the multisampled target and counts them; the scale is the
    // count per pixel (1 = pixels, `samples` = samples), rounded; a count more than 1/8 pixel per pixel
    // away from a whole multiple, above `samples` per pixel, 0 or no result (0xffffffff) gives 1: the
    // game's numbers stay as they are.
    inline int ScaleFromCalibration(unsigned int count, unsigned int pixels, int samples)
    {
        if (!pixels || count == 0xffffffffu || !count || samples < 1)
            return 1;
        unsigned int f = (count + pixels / 2) / pixels;
        if (f < 1 || f > (unsigned int)samples)
            return 1;
        unsigned int exact = f * pixels;
        unsigned int diff = count > exact ? count - exact : exact - count;
        return diff * 8 <= pixels ? (int)f : 1;
    }

    // A query result measured on the multisampled target, in pixels (rounded); 0xffffffff (not ready)
    // and 0 stay.
    inline unsigned int ScaleCount(unsigned int r, int scale)
    {
        if (scale <= 1 || r == 0xffffffffu)
            return r;
        return (r + (unsigned int)scale / 2) / (unsigned int)scale;
    }

    // The depth-stencil formats with stencil bits (D3DFMT_D15S1 73, D24S8 75, D24X4S4 79, D24FS8 83):
    // a Clear of the stencil plane is only valid on them.
    inline bool HasStencil(int d3dfmt)
    {
        return d3dfmt == 73 || d3dfmt == 75 || d3dfmt == 79 || d3dfmt == 83;
    }
}

#endif
