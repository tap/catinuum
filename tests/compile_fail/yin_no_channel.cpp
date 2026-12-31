// Copyright 2026 Timothy Place
//
// A pitch detector of no channel, which has no result.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector has a channel or more
// Never: error: .*error:

#include <cstddef>

#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_channels = 1;
#else
    constexpr std::size_t k_channels = 0;
#endif
    static_assert(sizeof(catinuum::yin<float, k_channels, 300, 120, 360>) > 0, "the type is formed");

} // namespace cf
