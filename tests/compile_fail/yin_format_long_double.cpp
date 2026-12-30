// Copyright 2026 Timothy Place
//
// A pitch detector in long double, a floating-point type and neither of the two it has.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector is float's or double's: in a fixed-point chain, convert to float or double
// Never: error: .*error:

#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using sample = double;
#else
    using sample = long double;
#endif
    static_assert(sizeof(catinuum::yin<sample, 1, 300, 120, 360>) > 0, "the type is formed");

} // namespace cf
