// Copyright 2026 Timothy Place
//
// A pitch detector whose longest period is 2 frames, the shortest lag a search has, so that no lag is
// left to search. A longest period of 3 frames compiles, under a window of 3.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector's longest period is 3 frames or more: under 3 no lag is left to search
// Never: error: .*error:

#include <cstddef>

#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_longest = 3;
#else
    constexpr std::size_t k_longest = 2;
#endif
    static_assert(sizeof(catinuum::yin<float, 1, k_longest, 3, 3>) > 0, "the type is formed");

} // namespace cf
