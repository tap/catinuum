// Copyright 2026 Timothy Place
//
// A tap of a pitch detector of no channel: the detector's refusal is the one error, and neither the
// port nor the analyzer contract adds one of its own beside it.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector has a channel or more
// Never: error: .*error:

#include <cstddef>

#include "catenae/tap.h"
#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_channels = 1;
#else
    constexpr std::size_t k_channels = 0;
#endif
    static_assert(sizeof(catenae::tap<1, catinuum::yin<float, k_channels, 300, 120, 360>>) > 0, "the type is formed");

} // namespace cf
