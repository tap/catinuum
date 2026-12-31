/// @file pitch_tables.h
/// @brief The low-pass of the chain that stands ahead of the pitch detector, as a constant: a
/// Butterworth of second order at 0.2 cycles per sample of the detector's rate, in float.
//
// Copyright 2026 Timothy Place
//
// The row and the numbers are `catenae::butterworth_design<float, 2>::from_spec()`'s at a cutoff of
// 0.2, written in hexadecimal so that a constant holds them bit for bit; they were printed on the
// hosted Linux leg's build (GCC 13, glibc's tan and sin), and `tests/test_pitch_tables.cpp` checks
// them against `from_spec()` on every leg. catenae's designer works in double, so an image that
// calls it links software double where the unit has none: the example's chains (pitch.h), the
// ratchet's rows of the chain and the probe set `yin` take this table, and no designer of catenae's
// is reachable from any of them.

#ifndef CATINUUM_EXAMPLES_PITCH_TABLES_H
#define CATINUUM_EXAMPLES_PITCH_TABLES_H

#include "catenae/biquad_design.h"

namespace example {

    /// The Butterworth of order 2 at 0.2: its one section, b0, b1, b2, a1 and a2, then its numbers
    /// (a nominal latency of 0.97 frames and 0.55 of deviation, tails of 218 and 20 frames).
    inline constexpr auto low_pass_at_0_2 = catenae::biquad_design<float, 1>::from_table(
        {{{0x1.a70f44p-3f, 0x1.a70f44p-2f, 0x1.a70f44p-3f, -0x1.7a6562p-2f, 0x1.9107d4p-3f}}},
        {0x1.f24db2p-1f, 0x1.18cc28p-1f, 218, 20, 0x1p-118f});

} // namespace example

#endif // CATINUUM_EXAMPLES_PITCH_TABLES_H
