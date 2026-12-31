// Copyright 2026 Timothy Place
//
// A pitch detector's design in q31, refused as the detector is, in the same words and once.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector is float's or double's: in a fixed-point chain, convert to float or double
// Never: error: .*error:

#include "catenae/sample_format.h"
#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using sample = double;
#else
    using sample = catenae::q31;
#endif
    static_assert(sizeof(catinuum::yin_design<sample, 300>) > 0, "the type is formed");

} // namespace cf
