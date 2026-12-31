// Copyright 2026 Timothy Place
//
// A pitch detector whose window of 360 frames is a frame under its longest period. A window equal to
// the longest period compiles.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector's window is at least its longest period: a shorter one can be wrong over
// Never: error: .*error:

#include <cstddef>

#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_longest = 360;
#else
    constexpr std::size_t k_longest = 361;
#endif
    static_assert(sizeof(catinuum::yin<float, 1, k_longest, 120, 360>) > 0, "the type is formed");

} // namespace cf
