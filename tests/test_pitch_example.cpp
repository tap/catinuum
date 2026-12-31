/// @file test_pitch_example.cpp
/// @brief The chains of examples/pitch.h for a host whose samples are fixed point: what they read of
/// q15, q31 and Q4.27 samples, against the float chains over the same samples made float.
//
// Copyright 2026 Timothy Place

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>

#include <gtest/gtest.h>

#include "catenae/chain.h"
#include "catenae/sample_format.h"
#include "pitch.h"

namespace {

    constexpr std::size_t k_frames = 48; ///< a call's frames, whole groups of every factor

    /// Whether `a` and `b` are the same bits.
    template <typename T>
    bool same_bits(const T& a, const T& b) {
        return std::memcmp(&a, &b, sizeof a) == 0;
    }


    /// Noise in a format whose 1 is `one`, within half of full scale, that comes again every
    /// `Factor` times 100 frames, a period of 100 of the detector's, through the format's chain by
    /// `Factor` and through the float chain, which takes each sample over `one`: whether each output
    /// sample and each of six results are the same bits, and each result from the fifth has the period.
    template <typename S, typename Raw, std::size_t Factor>
    void expect_the_float_chain(double one) {
        const auto& fixed        = example::fixed_pitch_by<S, Factor>;
        const auto& real         = example::pitch_by<Factor>;
        using fixed_t            = example::fixed_pitch_by_t<S, Factor>;
        using real_t             = example::pitch_by_t<Factor>;
        const auto    fixed_held = std::make_unique<catenae::memory_of<fixed_t>>();
        const auto    real_held  = std::make_unique<catenae::memory_of<real_t>>();
        std::size_t   apart      = 0;
        std::size_t   periods    = 0;
        std::uint32_t results    = 0;
        std::size_t   at         = 0;
        std::uint32_t seed       = 1;
        fixed.reset(fixed_held->state);
        real.reset(real_held->state);
        while (results < 6) {
            std::array<Raw, k_frames>            raw{};
            std::array<float, k_frames>          in{};
            std::array<float, k_frames / Factor> fixed_out{};
            std::array<float, k_frames / Factor> real_out{};
            for (std::size_t frame = 0; frame < k_frames; ++frame, ++at) {
                seed                = at % (100 * Factor) == 0 ? 1U : seed;
                seed                = seed * 1664525U + 1013904223U;
                const double sample = (static_cast<double>(seed) / 4294967296.0 - 0.5) * one;
                raw[frame]          = static_cast<Raw>(sample);
                in[frame]           = static_cast<float>(static_cast<double>(raw[frame]) / one);
            }
            static_cast<void>(fixed.process(*fixed_held, raw, fixed_out));
            static_cast<void>(real.process(*real_held, in, real_out));
            apart += same_bits(fixed_out, real_out) ? 0U : 1U;
            const auto& detector = catenae::stage<example::detector_t>(fixed);
            const auto& mine     = fixed_t::template stage_state<example::detector_t>(fixed_held->state);
            const auto& theirs   = real_t::template stage_state<example::detector_t>(real_held->state);
            ASSERT_EQ(detector.results_ready(mine), detector.results_ready(theirs));
            if (detector.results_ready(mine) != results) {
                results        = detector.results_ready(mine);
                const auto got = detector.result(mine)[0];
                apart += same_bits(got, detector.result(theirs)[0]) ? 0U : 1U;
                periods += got.period > 99.9F && got.period < 100.1F ? 1U : 0U;
            }
        }
        EXPECT_EQ(apart, 0U) << "by " << Factor;
        EXPECT_GE(periods, 2U) << "by " << Factor;
    }


    // A fixed-point host's chain, its samples made float at the head, reads what the float chain reads
    // of the same samples, bit for bit: in q31 by each of the five factors, and in q15 and Q4.27 by 4.
    // @relation(CAT-CONVERT-004, scope=function)
    TEST(pitch_example, AFixedPointHostReadsWhatTheFloatChainReads) {
        constexpr double q15_one   = 32768.0;
        constexpr double q31_one   = 2147483648.0;
        constexpr double q4_27_one = 134217728.0;
        expect_the_float_chain<catenae::q31, std::int32_t, 2>(q31_one);
        expect_the_float_chain<catenae::q31, std::int32_t, 3>(q31_one);
        expect_the_float_chain<catenae::q31, std::int32_t, 4>(q31_one);
        expect_the_float_chain<catenae::q31, std::int32_t, 8>(q31_one);
        expect_the_float_chain<catenae::q31, std::int32_t, 16>(q31_one);
        expect_the_float_chain<catenae::q15, std::int16_t, 4>(q15_one);
        expect_the_float_chain<catenae::q4_27, std::int32_t, 4>(q4_27_one);
    }

} // namespace
