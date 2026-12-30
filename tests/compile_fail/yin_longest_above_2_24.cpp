// Copyright 2026 Timothy Place
//
// A pitch detector whose longest period is a frame past 2^24, the first whole number float does not
// hold. Its design is refused in the same words, and they are printed once. 2^24 frames compiles.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector's longest period is at most 2\^24 frames: its designer counts lags in the
// Never: error: .*error:

#include <cstddef>

#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_longest = std::size_t{1} << 24U;
#else
    constexpr std::size_t k_longest = (std::size_t{1} << 24U) + 1;
#endif
    static_assert(sizeof(catinuum::yin<float, 1, k_longest, k_longest, k_longest>) > 0, "the type is formed");

} // namespace cf
