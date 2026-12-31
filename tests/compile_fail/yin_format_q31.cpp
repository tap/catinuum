// Copyright 2026 Timothy Place
//
// A pitch detector in q31, a fixed-point chain's format: it reads float or double, after a convert.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector is float's or double's: in a fixed-point chain, convert to float or double
// Never: error: .*error:

#include "catenae/sample_format.h"
#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using sample = float;
#else
    using sample = catenae::q31;
#endif
    static_assert(sizeof(catinuum::yin<sample, 1, 300, 120, 360>) > 0, "the type is formed");

} // namespace cf
