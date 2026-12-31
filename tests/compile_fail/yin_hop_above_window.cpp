// Copyright 2026 Timothy Place
//
// A pitch detector whose hop of 361 frames is a frame past its window, which is then no whole hop: such
// a detector would sum a window of no hops. A hop equal to the window compiles.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector's window is a whole number of its hops, a hop a frame or more: the window is
// Never: error: .*error:

#include <cstddef>

#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_hop = 360;
#else
    constexpr std::size_t k_hop = 361;
#endif
    static_assert(sizeof(catinuum::yin<float, 1, 300, k_hop, 360>) > 0, "the type is formed");

} // namespace cf
