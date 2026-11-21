// test_ms_select.cpp - tests of the multisample antialiasing of OUR rebuilt Kernel.dll
// (Kernel/MultiSample.cpp, docs/dll-rebuild/KERNEL_ASSESSMENT.md section 11), run by run_ms_tests.py:
//  * the pure decisions (Kernel/MultiSampleCalc.h): request normalization, the sample-count pick against a
//    fake device check (back-buffer AND depth format, a count whose surfaces fail to create), the quality
//    clamp, the occlusion-query calibration scale and the count scaling;
//  * the two exports of our DLL, resolved by name with GetProcAddress (as sh3.exe does), without a device:
//    SetMultiSampling's normalized request and GetMultiSampling's state before Init3DEngine.
// No window and no Direct3D device are created.
//
// Usage: test_ms_select.exe KERNEL_DLL    exit status = number of failed checks
#include <windows.h>
#include <stdio.h>
#include "MultiSampleCalc.h"
#include "MultiSample.h"

static int checks, fails;

static void check(bool ok, const char *what)
{
    checks++;
    if (!ok) {
        fails++;
        printf("FAIL %s\n", what);
    }
}

// a fake device: bit n of `target` / `depth` = count n is supported for that format
struct FakeDevice
{
    unsigned target, depth;
    int calls;
};

static bool FakeSupported(int n, void *ctx)
{
    FakeDevice *d = (FakeDevice *)ctx;
    d->calls++;
    return (d->target >> n & 1) && (d->depth >> n & 1);
}

static void TestPick()
{
    using namespace ms;
    check(NormalizeRequest(0) == 0 && NormalizeRequest(1) == 0 && NormalizeRequest(-4) == 0, "normalize off");
    check(NormalizeRequest(2) == 2 && NormalizeRequest(4) == 4 && NormalizeRequest(16) == 16, "normalize counts");
    check(NormalizeRequest(17) == 16 && NormalizeRequest(1000) == 16, "normalize clamp");

    FakeDevice all = { 0xfffc, 0xfffc, 0 };                 // 2..15 (and not 16)
    check(PickSamples(4, 0, FakeSupported, &all) == 4, "pick 4 of all");
    check(PickSamples(16, 0, FakeSupported, &all) == 15, "pick 16 -> 15");
    check(PickSamples(0, 0, FakeSupported, &all) == 0 && PickSamples(1, 0, FakeSupported, &all) == 0, "pick off");
    FakeDevice typical = { (1 << 2) | (1 << 4) | (1 << 8), (1 << 2) | (1 << 4) | (1 << 8), 0 };
    check(PickSamples(8, 0, FakeSupported, &typical) == 8, "pick 8");
    check(PickSamples(6, 0, FakeSupported, &typical) == 4, "pick 6 -> 4");
    check(PickSamples(3, 0, FakeSupported, &typical) == 2, "pick 3 -> 2");
    check(PickSamples(16, 0, FakeSupported, &typical) == 8, "pick 16 -> 8");
    // the depth format decides too: 8 only for the target
    FakeDevice depth4 = { (1 << 2) | (1 << 4) | (1 << 8), (1 << 2) | (1 << 4), 0 };
    check(PickSamples(8, 0, FakeSupported, &depth4) == 4, "depth format limits 8 -> 4");
    // surfaces of 4 could not be created: the next try is below 4
    check(PickSamples(8, 4, FakeSupported, &typical) == 2, "below 4 -> 2");
    check(PickSamples(8, 2, FakeSupported, &typical) == 0, "below 2 -> none");
    FakeDevice none = { 0, 0, 0 };
    check(PickSamples(8, 0, FakeSupported, &none) == 0 && none.calls == 7, "none: 8..2 checked, 0");
    FakeDevice targetOnly = { 0xfffc, 0, 0 };
    check(PickSamples(4, 0, FakeSupported, &targetOnly) == 0, "no depth support: 0");

    check(PickQuality(0, 4, 4) == 0 && PickQuality(3, 4, 4) == 3 && PickQuality(9, 4, 2) == 1, "quality clamp");
    check(PickQuality(-1, 4, 4) == 0 && PickQuality(2, 0, 0) == 0 && PickQuality(2, 1, 8) == 0, "quality edges");

    check(ScaleFromCalibration(256, 256, 4) == 1, "calibration: pixels");
    check(ScaleFromCalibration(1024, 256, 4) == 4, "calibration: samples 4");
    check(ScaleFromCalibration(2048, 256, 8) == 8 && ScaleFromCalibration(512, 256, 2) == 2, "calibration 8, 2");
    check(ScaleFromCalibration(1020, 256, 4) == 4 && ScaleFromCalibration(1030, 256, 4) == 4, "calibration near");
    check(ScaleFromCalibration(896, 256, 4) == 1, "calibration 3.5 per pixel: 1");
    check(ScaleFromCalibration(2048, 256, 4) == 1, "calibration above samples: 1");
    check(ScaleFromCalibration(0, 256, 4) == 1 && ScaleFromCalibration(0xffffffffu, 256, 4) == 1, "no result: 1");
    check(ScaleCount(3072 * 4, 4) == 3072 && ScaleCount(6, 4) == 2 && ScaleCount(5, 4) == 1, "scale count");
    check(ScaleCount(777, 1) == 777 && ScaleCount(0xffffffffu, 4) == 0xffffffffu && ScaleCount(0, 4) == 0,
          "scale count: 1, not ready, 0");
    check(HasStencil(75) && HasStencil(73) && HasStencil(79) && HasStencil(83), "stencil formats");
    check(!HasStencil(77) && !HasStencil(80) && !HasStencil(71) && !HasStencil(0), "no stencil formats");
}

static void TestExports(const char *dll)
{
    HMODULE k = LoadLibraryExA(dll, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    check(k != NULL, "LoadLibrary of our Kernel.dll");
    if (!k)
        return;
    KernelSetMultiSamplingFn set = (KernelSetMultiSamplingFn)GetProcAddress(k, KERNEL_MS_SET_NAME);
    KernelGetMultiSamplingFn get = (KernelGetMultiSamplingFn)GetProcAddress(k, KERNEL_MS_GET_NAME);
    check(set != NULL && get != NULL, "both exports resolve by name");
    if (set && get) {
        int q = -1, st = -1, sc = -1;
        check(get(&q, &st, &sc) == 0 && q == 0 && st == KERNEL_MS_OFF && sc == 1, "initial state: off");
        check(get(0, 0, 0) == 0, "NULL pointers accepted");
        check(set(4, 0) == 4, "request 4");
        check(get(&q, &st, &sc) == 0 && st == KERNEL_MS_PENDING && sc == 1, "pending without a device");
        check(set(8, 3) == 8 && set(1, 0) == 0 && set(-3, 0) == 0 && set(99, 0) == 16 && set(3, -5) == 3,
              "requests normalized");
        check(get(&q, &st, &sc) == 0 && st == KERNEL_MS_PENDING, "still pending");
        check(set(0, 0) == 0, "request off");
        check(get(&q, &st, &sc) == 0 && st == KERNEL_MS_OFF, "off again");
    }
    // the original's export is still there and unchanged in name
    check(GetProcAddress(k, "?SetAntiAliasing@@YAHE_N@Z") != NULL, "SetAntiAliasing still exported");
    check(FreeLibrary(k) != 0, "FreeLibrary");
}

int main(int argc, char **argv)
{
    TestPick();
    if (argc > 1)
        TestExports(argv[1]);
    else
        check(false, "usage: test_ms_select.exe KERNEL_DLL");
    printf("test_ms_select: %d checks, %d failed\n", checks, fails);
    return fails;
}
