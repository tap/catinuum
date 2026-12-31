/// @file test_pitch_tables.cpp
/// @brief The table of examples/pitch_tables.h, the low-pass the example's chains, the ratchet's rows
/// and the probe set `yin` run, against catenae's designer.
//
// Copyright 2026 Timothy Place
//
// The table was printed by `butterworth_design<float, 2>::from_spec()` on the hosted Linux leg's
// build, whose maths library is glibc's on x86-64: there it is the designer's bit for bit. Where
// another maths library rounds the double design's tangent or sine otherwise it is within a float
// ulp a coefficient and a frame a tail, as catenae holds its own examples' tables.

#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>

#include <gtest/gtest.h>

#include "catenae/biquad.h"
#include "pitch_tables.h"

namespace {

#if defined(__GLIBC__) && defined(__x86_64__)
    constexpr bool k_printed_here = true; ///< the maths library the table was printed over
#else
    constexpr bool k_printed_here = false;
#endif

    /// Whether `a` and `b` are the same bits.
    bool same_bits(float a, float b) {
        return std::memcmp(&a, &b, sizeof a) == 0;
    }


    /// Whether `b` is `a` or a float beside it; where the table was printed, whether it is `a`'s bits.
    bool as_printed(float a, float b) {
        if (k_printed_here) {
            return same_bits(a, b);
        }
        const float up   = std::nextafter(a, std::numeric_limits<float>::infinity());
        const float down = std::nextafter(a, -std::numeric_limits<float>::infinity());
        return b >= down && b <= up;
    }


    /// Whether two counts of frames are the same; off the leg the table was printed on, within a frame.
    bool as_counted(std::size_t a, std::size_t b) {
        const std::size_t apart = a > b ? a - b : b - a;
        return apart <= (k_printed_here ? 0U : 1U);
    }


    // `from_table()` took the table, in a constant, and what it holds is the design `from_spec()`
    // makes at a cutoff of 0.2: its section, its latency, its tails and its residue.
    // @relation(CAT-BIQUAD-DESIGN-005, scope=function)
    TEST(pitch_tables, TheLowPassIsTheDesigners) {
        constexpr auto table = example::low_pass_at_0_2;
        const auto     spec  = catenae::butterworth_spec{}.with_cutoff(0.2);
        const auto     made  = catenae::butterworth_design<float, 2>::from_spec(spec);
        ASSERT_TRUE(made.has_value());
        for (std::size_t j = 0; j < 5; ++j) {
            EXPECT_TRUE(as_printed(table.table()[0][j], made->table()[0][j])) << "coefficient " << j;
        }
        EXPECT_TRUE(as_printed(table.latency().nominal, made->latency().nominal));
        EXPECT_TRUE(as_printed(table.latency().deviation, made->latency().deviation));
        EXPECT_TRUE(as_counted(table.tail_frames(), made->tail_frames()));
        EXPECT_TRUE(as_counted(table.practical_tail_frames(), made->practical_tail_frames()));
        EXPECT_TRUE(same_bits(table.flush_residue(), made->flush_residue()));
    }

} // namespace
