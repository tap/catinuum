// Copyright 2026 Timothy Place
//
// A tap of a pitch detector in q31: the detector's refusal is the one error, and the analyzer contract
// adds none of its own beside it.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector is float's or double's: in a fixed-point chain, convert to float or double
// Never: error: .*error:

#include "catenae/sample_format.h"
#include "catenae/tap.h"
#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using sample = float;
#else
    using sample = catenae::q31;
#endif
    static_assert(sizeof(catenae::tap<1, catinuum::yin<sample, 1, 300, 120, 360>>) > 0, "the type is formed");

} // namespace cf
