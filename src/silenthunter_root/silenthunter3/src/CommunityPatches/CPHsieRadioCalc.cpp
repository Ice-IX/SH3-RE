// CPHsieRadioCalc.cpp -- the pure computation of H.sie V16B1's "BDU Messages" (hsie.bdu_messages) with
// Stiebler 4C's "BdU message improvement" (stiebler.bdu_message_improvement) as an option (WP6; declared in
// CPHsieRadio.h).  No game data: src/tests/CommunityPatches/test_cp_radio.cpp links this TU alone.
// Re-implemented from the documented logic (docs/community-patches/INVENTORY.md "H.sie B"; checked against
// GWX's cave 0x634192 and the H.sie V16B1 image's); no patch code is copied.
#ifdef CP_ENABLED
#include "CPHsieRadio.h"

namespace cp
{
namespace radio
{

// H.sie V16B1: the tonnage category (0x63439c; 20000 t per step)
int BdUCategoryOf(int tonnage)
{
    if (tonnage < 1000)
        return 0;
    int c = tonnage / 20000;
    if (c < 0)
        c = 0;
    if (c > 5)
        c = 5;
    return 1 + c;
}

// H.sie V16B1: BDU Messages (0x634192); Stiebler 4C's variant where `in.stiebler` says so.  The random
// calls are made in the patch's order (Kernel Random32, masked).
int BdUReplyOf(const BdUInput& in, int* lastTonnage, const RadioRng& rng)
{
    if (in.id != 0x1065 && in.id != 0x1066)
        return in.id;
    int ton = in.allied - in.neutral - in.axis;
    int last = *lastTonnage;
    int lastCat = BdUCategoryOf(last);
    int curCat = BdUCategoryOf(ton);
    if ((rng.raw(rng.ctx) & 15) == 0)
        return 4836;                                    // error in transmission (1/16)
    int delta = ton - last;
    // H.sie remembers the tonnage of this answer; Stiebler grades the whole patrol (memory 0)
    *lastTonnage = in.stiebler ? 0 : ton;
    bool damaged = in.hullLow || in.fuelLow;
    if (damaged && (rng.raw(rng.ctx) & 1) == 0) {
        if (!in.stiebler)
            return 4837;                                // start return
        return in.fuelLow && !in.hullLow ? 4837 : in.hullMessageId;
    }
    if (delta > 0) {
        if (curCat > lastCat && curCat >= 2)
            return 4838 + curCat - 2;                   // a new tonnage category
        if ((rng.raw(rng.ctx) & (in.stiebler ? 3u : 7u)) == 0)
            goto ack;
        if (delta >= 15000)
            return 4843 + (int)(rng.raw(rng.ctx) & 1);
        if (delta >= 10000)
            return 4845 + (int)(rng.raw(rng.ctx) & 1);
        if (delta >= 5000)
            return 4847 + (int)(rng.raw(rng.ctx) & 3);
        if (delta < 2000)
            goto ack;
        if (in.stiebler) {
            if ((rng.raw(rng.ctx) & 1) != 0)
                goto ack;
        } else {
            if ((rng.raw(rng.ctx) & 3) == 0)
                goto ack;
        }
        return 4847 + (int)(rng.raw(rng.ctx) & 3);
    }
    if (delta < 0 && ton < 0)
        return 4835;                                    // only sink hostile ships
    if (damaged)
        goto ack;
    if ((rng.raw(rng.ctx) & ((2u << curCat) - 1)) == 0)
        return 4859 + (int)(rng.raw(rng.ctx) & 3);      // be more aggressive
ack:
    return 4851 + (int)(rng.raw(rng.ctx) & 7);          // acknowledgement
}

} // namespace radio
} // namespace cp
#endif
