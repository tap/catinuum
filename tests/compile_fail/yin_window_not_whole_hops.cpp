// Copyright 2026 Timothy Place
//
// A pitch detector whose window of 361 frames is three hops of 120 and a frame more: a window is summed
// by hops.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector's window is a whole number of its hops, a hop a frame or more: the window is
// Never: error: .*error:

#include <cstddef>

#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_window = 360;
#else
    constexpr std::size_t k_window = 361;
#endif
    static_assert(sizeof(catinuum::yin<float, 1, 300, 120, k_window>) > 0, "the type is formed");

} // namespace cf
