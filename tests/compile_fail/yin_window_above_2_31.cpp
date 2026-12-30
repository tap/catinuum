// Copyright 2026 Timothy Place
//
// A pitch detector whose window, one hop, is a frame past 2^31: the state counts frames in 32 bits.
// 2^31 frames compiles.
// @relation(CTN-YIN-001, scope=line)
// Expect: catinuum: a pitch detector's window is at most 2\^31 frames: its counts of frames are 32 bits
// Never: error: .*error:

#include <cstddef>

#include "catinuum/yin.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_window = std::size_t{1} << 31U;
#else
    constexpr std::size_t k_window = (std::size_t{1} << 31U) + 1;
#endif
    static_assert(sizeof(catinuum::yin<float, 1, 300, k_window, k_window>) > 0, "the type is formed");

} // namespace cf
