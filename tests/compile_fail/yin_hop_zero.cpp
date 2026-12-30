// Copyright 2026 Timothy Place
//
// A pitch detector with a hop of no frames, which no result would end.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector's window is a whole number of its hops, a hop a frame or more: the window is
// Never: error: .*error:

#include <cstddef>

#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_hop = 120;
#else
    constexpr std::size_t k_hop = 0;
#endif
    static_assert(sizeof(catinuum::yin<float, 1, 300, k_hop, 360>) > 0, "the type is formed");

} // namespace cf
