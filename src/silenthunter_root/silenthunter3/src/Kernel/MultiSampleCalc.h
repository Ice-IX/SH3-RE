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

    // The depth-stencil formats with stencil bits (D3DFMT_D15S1 73, D24S8 75, D24X4S4 79, D24FS8 83):
    // a Clear of the stencil plane is only valid on them.
    inline bool HasStencil(int d3dfmt)
    {
        return d3dfmt == 73 || d3dfmt == 75 || d3dfmt == 79 || d3dfmt == 83;
    }
}

#endif
