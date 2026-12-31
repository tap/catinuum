// Copyright 2026 Timothy Place
//
// A pitch detector's design for a longest period a frame past 2^17, in double, which would hold its
// 32nds: the limit is the same in either format, and the design is refused in the detector's words.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector's longest period is at most 2\^17 frames: a period counts 32nds of a lag in the
// Never: error: .*error:

#include <cstddef>

#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_longest = std::size_t{1} << 17U;
#else
    constexpr std::size_t k_longest = (std::size_t{1} << 17U) + 1;
#endif
    static_assert(sizeof(catinuum::yin_design<double, k_longest>) > 0, "the type is formed");

} // namespace cf
