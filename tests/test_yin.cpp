/// @file test_yin.cpp
/// @brief The pitch detector's promises: its type and its designer, the sums it holds, the dip, the
/// period and the aperiodicity against a model, what has no pitch, any input, what a result rests on,
/// any split, channels, a design set between calls, rest, the rows and the pins.
//
// Copyright 2026 Timothy Place
//
// A result that is compared by its bits comes from a signal made by integer arithmetic alone
// (yin_support.h). The maths library is called in one place, the rows' formula written again, whose
// comparison has a margin.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "catenae/analyzer_traits.h"
#include "catenae/chain.h"
#include "catenae/expected.h"
#include "catenae/port.h"
#include "catenae/span.h"
#include "catenae/tap.h"
#include "catenae/xorshift.h"
#include "catenae_test/analyzer_harness.h"
#include "catenae_test/floating_point.h"
#include "catenae_test/harness.h"
#include "catinuum/yin.h"
#include "support/yin_fingerprints.h"
#include "yin_support.h"

#if !defined(CATENAE_TEST_EMULATED)
#include "catenae/biquad.h"
#include "catenae/biquad_design.h"
#include "catenae/iir_cascade.h"
#include "catenae/profile.h"
#include "catenae/sanitize.h"
#endif

namespace {

    using catenae::status;
    using yin_support::bits_of;
    using yin_support::counts;
    using yin_support::fine;
    using yin_support::level;
    using yin_support::made;
    using yin_support::model_design;
    using yin_support::model_result;
    using yin_support::model_story;
    using yin_support::model_tally;
    using yin_support::noise;
    using yin_support::rig;
    using yin_support::same;
    using yin_support::same_bytes;
    using yin_support::samples;
    using yin_support::scaled;
    using yin_support::step_of;
    using yin_support::sum;
    using yin_support::then;
    using yin_support::wave;
    using yin_support::yin;
    using yin_support::yin_design;
    using yin_support::yin_result;
    using yin_support::yin_spec;


    /// The usual detector's type in S, and two small ones: one whose hop is two passes of four frames
    /// and whose window is six hops, and the least a type can be, a longest period of 3 frames in a
    /// window of 3, a result every frame.
    template <typename S>
    using usual = yin<S, 1, 300, 120, 360>;

    template <typename S>
    using small = yin<S, 1, 40, 8, 48>;

    template <typename S>
    using tiny = yin<S, 1, 3, 1, 3>;

    /// A number in S, rounded once.
    template <typename S>
    constexpr S as(double value) noexcept {
        return static_cast<S>(value);
    }

    /// The usual detector's spec: the paper's threshold and a highest pitch of 0.175 cycles per sample.
    template <typename S>
    constexpr yin_spec<S> usual_spec() noexcept {
        return yin_spec<S>{}.with_highest(as<S>(0.175));
    }

    /// The frames a result of `Detector` rests on: its window and the lags summed before it.
    template <typename Detector>
    constexpr std::size_t rests_on() noexcept {
        return Detector::window_frames + yin_support::longest_period<Detector>::value + yin_support::lags_past;
    }

    template <typename S>
    class yin_promises : public ::testing::Test {};

    using formats = ::testing::Types<float, double>;
    TYPED_TEST_SUITE(yin_promises, formats, );


    // --- The type --------------------------------------------------------------------------------

    template <typename Detector, typename S, std::size_t Ch, std::size_t Longest, std::size_t Hop, std::size_t Window>
    constexpr bool is_the_analyzer() noexcept {
        using traits = catenae::analyzer_traits<Detector>;
        return catenae::is_analyzer<Detector>::value
               && std::is_same<typename traits::input_port, catenae::port<S, Ch>>::value
               && std::is_same<typename Detector::input_port, catenae::port<S, Ch>>::value
               && std::is_same<typename traits::result_type, std::array<yin_result<S>, Ch>>::value
               && std::is_same<typename Detector::design_type, yin_design<S, Longest>>::value
               && std::is_same<typename Detector::spec_type, yin_spec<S>>::value && Detector::hop_frames == Hop
               && Detector::window_frames == Window && traits::rests_at_zero && Detector::rests_at_zero
               && std::is_trivially_copyable<Detector>::value
               && std::is_trivially_copyable<typename Detector::state>::value
               && std::is_aggregate<typename Detector::state>::value
               && std::is_constructible<Detector, const yin_design<S, Longest>&>::value
               && !std::is_default_constructible<Detector>::value;
    }

    static_assert(is_the_analyzer<yin<float, 1, 300, 120, 360>, float, 1, 300, 120, 360>(), "the usual detector");
    static_assert(is_the_analyzer<yin<double, 2, 300, 120, 360>, double, 2, 300, 120, 360>(), "in double, stereo");
    static_assert(is_the_analyzer<yin<float, 3, 3, 1, 3>, float, 3, 3, 1, 3>(),
                  "a longest period of 3, a window of it");
    static_assert(is_the_analyzer<yin<double, 1, 40, 40, 40>, double, 1, 40, 40, 40>(), "a window of one hop");

    // A period and an aperiodicity in S, and nothing else.
    static_assert(sizeof(yin_result<float>) == 2 * sizeof(float) && sizeof(yin_result<double>) == 2 * sizeof(double),
                  "a result's two members");
    static_assert(std::is_same<decltype(yin_result<float>::period), float>::value
                      && std::is_same<decltype(yin_result<double>::aperiodicity), double>::value,
                  "a result's members are S's");

    // The type's members, read through an object as a caller reads them.
    // @relation(CTN-YIN-001, scope=function)
    TYPED_TEST(yin_promises, IsAnAnalyzerMadeFromADesign) {
        using detector    = usual<TypeParam>;
        const auto design = yin_design<TypeParam, 300>::from_spec(usual_spec<TypeParam>());
        ASSERT_TRUE(design.has_value());
        detector held(*design);
        static_assert(noexcept(held.design()) && noexcept(held.set_design(*design)), "neither can fail");
        EXPECT_EQ(held.design().shortest(), 5U);
        EXPECT_EQ(held.design().longest(), 300U);
        const auto other =
            yin_design<TypeParam, 300>::from_spec(yin_spec<TypeParam>{}.with_lowest(TypeParam{1} / TypeParam{64}));
        ASSERT_TRUE(other.has_value());
        held.set_design(*other);
        EXPECT_EQ(held.design().shortest(), 2U);
        EXPECT_EQ(held.design().longest(), 64U);
        const auto by_spec = detector::from_spec(usual_spec<TypeParam>());
        ASSERT_TRUE(by_spec.has_value());
        EXPECT_TRUE(same_bytes(by_spec->design(), *design));
        // The tap deduces its channels, and its port is the detector's.
        const catenae::tap over{*by_spec};
        static_assert(std::is_same<decltype(over), const catenae::tap<1, detector>>::value, "a tap of one channel");
    }

    // The state is the past frames, each hop's sums, the hop so far, one curve and the latest result.
    template <typename S, std::size_t Ch, std::size_t Longest, std::size_t Hop, std::size_t Window>
    constexpr bool state_is_the_cards() noexcept {
        const std::size_t values = Ch * (2 * (Longest + 13) + (Window / Hop + 1) * (Longest + 10) + 2) + Longest + 10;
        return sizeof(typename yin<S, Ch, Longest, Hop, Window>::state) == values * sizeof(S) + 16;
    }

    // @relation(CTN-YIN-001, CTN-YIN-016, scope=function)
    TEST(yin_type, TakesTheMemoryItsCardStates) {
        EXPECT_TRUE((state_is_the_cards<float, 1, 300, 120, 360>()));
        EXPECT_TRUE((state_is_the_cards<float, 2, 300, 120, 360>()));
        EXPECT_TRUE((state_is_the_cards<double, 1, 300, 120, 360>()));
        EXPECT_TRUE((state_is_the_cards<double, 3, 40, 8, 48>()));
        EXPECT_TRUE((state_is_the_cards<float, 1, 3, 1, 3>()));
        EXPECT_EQ(sizeof(usual<float>::state), 8728U);
        EXPECT_EQ(sizeof(yin<float, 2, 300, 120, 360>::state), 16200U);
        EXPECT_EQ(sizeof(usual<double>::state), 17440U);
        EXPECT_EQ(sizeof(usual<float>), 12U);
        EXPECT_EQ(sizeof(usual<double>), 16U);
        // The rows are the kernel's constants, reached there since nothing public names them.
        EXPECT_EQ(sizeof(catinuum::detail::k_yin_rows<float>), 2048U);
    }

    // Every generic check of an analyzer, and its tap's as a stage, as the consumer's project runs
    // them over its own.
    template <typename Detector>
    void passes_the_generic_checks(const Detector& detector) {
        EXPECT_TRUE(catenae_test::results_ignore_storage(detector));
        EXPECT_TRUE(catenae_test::results_complete_each_hop(detector));
        EXPECT_TRUE(catenae_test::reading_changes_nothing(detector));
        EXPECT_TRUE(catenae_test::splitting_gives_the_same_results(detector));
        EXPECT_TRUE(catenae_test::reset_ignores_storage(catenae::tap{detector}));
        EXPECT_TRUE(catenae_test::splitting_is_bit_exact(catenae::tap{detector}));
    }

    // @relation(CTN-YIN-001, CTN-YIN-011, CAT-OUTSIDE-004, CAT-ANALYZER-006, CAT-ANALYZER-007, scope=function)
    TYPED_TEST(yin_promises, PassesTheGenericChecksOfAnAnalyzer) {
        passes_the_generic_checks(made<small<TypeParam>>(yin_spec<TypeParam>{}));
        passes_the_generic_checks(made<yin<TypeParam, 2, 7, 5, 15>>(yin_spec<TypeParam>{}));
        passes_the_generic_checks(made<tiny<TypeParam>>(yin_spec<TypeParam>{}));
    }

#if !defined(CATENAE_TEST_EMULATED)
    // @relation(CTN-YIN-001, CTN-YIN-011, CAT-OUTSIDE-004, CAT-ANALYZER-006, CAT-ANALYZER-007, scope=function)
    TEST(yin_type, TheUsualDetectorPassesTheGenericChecks) {
        passes_the_generic_checks(made<usual<float>>(usual_spec<float>()));
        passes_the_generic_checks(made<usual<double>>(usual_spec<double>()));
        passes_the_generic_checks(made<yin<float, 2, 300, 120, 360>>(usual_spec<float>()));
    }
#endif


    // --- The designer ----------------------------------------------------------------------------

    /// Whether the designer of a type whose longest period is `Longest` makes of `spec` the lags
    /// `shortest` to `longest` at the spec's threshold.
    template <typename S, std::size_t Longest>
    constexpr bool designs(const yin_spec<S>& spec, std::uint32_t shortest, std::uint32_t longest) noexcept {
        const auto design = yin_design<S, Longest>::from_spec(spec);
        return design.has_value() && design->shortest() == shortest && design->longest() == longest
               && same(design->threshold(), spec.threshold);
    }

    /// Whether the designer refuses `spec` with `why`.
    template <typename S, std::size_t Longest>
    constexpr bool refuses(const yin_spec<S>& spec, status why) noexcept {
        const auto design = yin_design<S, Longest>::from_spec(spec);
        return !design.has_value() && design.error() == why;
    }

    /// A pitch `by` epsilons above the one whose period is `frames`, a power of two.
    template <typename S>
    constexpr S pitch_near(int frames, int by) noexcept {
        return S{1} / static_cast<S>(frames) * (S{1} + static_cast<S>(by) * std::numeric_limits<S>::epsilon());
    }

    template <typename S>
    constexpr bool spec_has_its_defaults() noexcept {
        constexpr yin_spec<S> spec{};
        constexpr yin_spec<S> set = spec.with_lowest(as<S>(0.01)).with_highest(as<S>(0.25)).with_threshold(as<S>(0.2));
        return same(spec.lowest, S{0}) && same(spec.highest, S{0}) && same(spec.threshold, as<S>(0.1))
               && same(set.lowest, as<S>(0.01)) && same(set.highest, as<S>(0.25)) && same(set.threshold, as<S>(0.2))
               && same(spec.with_lowest(as<S>(0.5)).highest, S{0})
               && same(spec.with_highest(as<S>(0.5)).threshold, spec.threshold)
               && same(spec.with_threshold(as<S>(0.5)).lowest, S{0}) && std::is_aggregate<yin_spec<S>>::value;
    }

    template <typename S>
    constexpr bool designer_takes_the_lags() noexcept {
        constexpr yin_spec<S> spec{};
        // No member written: the type's own range, in every type.
        return designs<S, 300>(spec, 2, 300) && designs<S, 3>(spec, 2, 3) && designs<S, 4>(spec, 2, 4)
               && designs<S, 1019>(spec, 2, 1019)
               && designs<S, 131072>(spec, 2, 131072)
               // The shortest lag is the whole part of 1 / highest, the longest 1 / lowest raised to a whole lag.
               && designs<S, 300>(usual_spec<S>(), 5, 300) && designs<S, 300>(spec.with_highest(as<S>(0.3)), 3, 300)
               && designs<S, 300>(spec.with_highest(as<S>(0.5)), 2, 300)
               && designs<S, 300>(spec.with_highest(as<S>(0.03)), 33, 300)
               && designs<S, 300>(spec.with_lowest(as<S>(0.03)), 2, 34)
               && designs<S, 300>(spec.with_lowest(as<S>(0.0034)), 2, 295)
               && designs<S, 300>(spec.with_lowest(as<S>(0.3)), 2, 4)
               && designs<S, 3>(spec.with_lowest(as<S>(0.4)), 2, 3)
               && designs<S, 300>(spec.with_lowest(as<S>(0.03)).with_highest(as<S>(0.07)).with_threshold(as<S>(0.35)),
                                  14, 34)
               // A range of one lag is a range.
               && designs<S, 300>(spec.with_lowest(as<S>(0.095)).with_highest(as<S>(0.1)), 10, 11);
    }

    template <typename S>
    constexpr bool designer_takes_a_quotient_by_a_whole_lag() noexcept {
        constexpr yin_spec<S> spec{};
        // Four epsilons from a whole lag is that lag, as three are, and five is the next one outward.
        return designs<S, 300>(spec.with_highest(pitch_near<S>(8, 0)), 8, 300)
               && designs<S, 300>(spec.with_highest(pitch_near<S>(8, 3)), 8, 300)
               && designs<S, 300>(spec.with_highest(pitch_near<S>(8, 4)), 8, 300)
               && designs<S, 300>(spec.with_highest(pitch_near<S>(8, 5)), 7, 300)
               && designs<S, 300>(spec.with_highest(pitch_near<S>(8, -3)), 8, 300)
               && designs<S, 300>(spec.with_lowest(pitch_near<S>(16, 0)), 2, 16)
               && designs<S, 300>(spec.with_lowest(pitch_near<S>(16, -3)), 2, 16)
               && designs<S, 300>(spec.with_lowest(pitch_near<S>(16, -4)), 2, 16)
               && designs<S, 300>(spec.with_lowest(pitch_near<S>(16, -5)), 2, 17)
               && designs<S, 300>(spec.with_lowest(pitch_near<S>(16, 3)), 2, 16)
               // So the type's own lowest pitch is one it has, though four epsilons under it.
               && designs<S, 256>(spec.with_lowest(pitch_near<S>(256, -3)), 2, 256)
               && designs<S, 256>(spec.with_lowest(pitch_near<S>(256, -4)), 2, 256)
               && refuses<S, 256>(spec.with_lowest(pitch_near<S>(256, -5)), status::out_of_range);
    }

    /// Whether a pitch four epsilons over the one whose period is `frames`, a power of two, is a
    /// highest pitch of that lag, and one four epsilons under it a lowest pitch of that lag.
    template <typename S>
    constexpr bool four_epsilons_are_the_lag(int frames) noexcept {
        const auto lag = static_cast<std::uint32_t>(frames);
        return designs<S, 300>(yin_spec<S>{}.with_highest(pitch_near<S>(frames, 4)), lag, 300)
               && designs<S, 300>(yin_spec<S>{}.with_lowest(pitch_near<S>(frames, -4)), 2, lag);
    }

    /// Whether 1 / `Longest` is a lowest pitch the type of that `Longest` has, and a highest one that
    /// a type of one lag more has.
    template <typename S, std::size_t Longest>
    constexpr bool has_its_own_lowest() noexcept {
        constexpr S pitch = S{1} / static_cast<S>(Longest);
        return designs<S, Longest>(yin_spec<S>{}.with_lowest(pitch), 2, static_cast<std::uint32_t>(Longest))
               && designs<S, Longest + 1>(yin_spec<S>{}.with_highest(pitch), static_cast<std::uint32_t>(Longest),
                                          static_cast<std::uint32_t>(Longest + 1));
    }

    /// How many of the types whose longest periods are `from` + `I` have their own lowest pitch.
    template <typename S, std::size_t From, std::size_t... I>
    constexpr std::size_t count_own_lowest(std::index_sequence<I...> /*unused*/) noexcept {
        const bool  each[] = {has_its_own_lowest<S, From + I>()...};
        std::size_t count  = 0;
        for (const bool one : each) {
            count += one ? 1U : 0U;
        }
        return count;
    }

    static_assert(spec_has_its_defaults<float>() && spec_has_its_defaults<double>(), "a spec's members and setters");
    static_assert(designer_takes_the_lags<float>() && designer_takes_the_lags<double>(), "the lags of a spec");
    static_assert(designer_takes_a_quotient_by_a_whole_lag<float>()
                      && designer_takes_a_quotient_by_a_whole_lag<double>(),
                  "four epsilons of a whole lag");
    static_assert(four_epsilons_are_the_lag<float>(4) && four_epsilons_are_the_lag<float>(8)
                      && four_epsilons_are_the_lag<float>(16) && four_epsilons_are_the_lag<float>(64)
                      && four_epsilons_are_the_lag<float>(256),
                  "four epsilons either way in float, at lags of 4 to 256");
    static_assert(four_epsilons_are_the_lag<double>(4) && four_epsilons_are_the_lag<double>(8)
                      && four_epsilons_are_the_lag<double>(16) && four_epsilons_are_the_lag<double>(64)
                      && four_epsilons_are_the_lag<double>(256),
                  "four epsilons either way in double, at lags of 4 to 256");
    static_assert(count_own_lowest<float, 20>(std::make_index_sequence<1000>{}) == 1000,
                  "1 / Longest in float, for every Longest from 20 to 1019");
    static_assert(count_own_lowest<double, 20>(std::make_index_sequence<1000>{}) == 1000,
                  "1 / Longest in double, for every Longest from 20 to 1019");

    /// A value the compiler cannot fold, so that the designer runs where the test does.
    template <typename T>
    T at_run_time(T value) {
        volatile T held = value;
        return held;
    }

    // The same answers where the designer runs on the target, with pitches made there.
    // @relation(CTN-YIN-002, scope=function)
    TYPED_TEST(yin_promises, TheDesignerMakesTheLagsAtRunTime) {
        using real = TypeParam;
        const yin_spec<real> spec{at_run_time(real{0}), at_run_time(real{0}), at_run_time(as<real>(0.1))};
        EXPECT_TRUE((designs<real, 300>(spec, 2, 300)));
        EXPECT_TRUE((designs<real, 3>(spec, 2, 3)));
        EXPECT_TRUE((designs<real, 131072>(spec, 2, 131072)));
        EXPECT_TRUE((designs<real, 300>(spec.with_highest(at_run_time(as<real>(0.175))), 5, 300)));
        EXPECT_TRUE((designs<real, 300>(spec.with_lowest(at_run_time(as<real>(0.0034))), 2, 295)));
        EXPECT_TRUE((designs<real, 300>(spec.with_highest(at_run_time(pitch_near<real>(8, 3))), 8, 300)));
        EXPECT_TRUE((designs<real, 300>(spec.with_highest(at_run_time(pitch_near<real>(8, 5))), 7, 300)));
        EXPECT_TRUE((designs<real, 300>(spec.with_lowest(at_run_time(pitch_near<real>(16, -3))), 2, 16)));
        EXPECT_TRUE((designs<real, 300>(spec.with_lowest(at_run_time(pitch_near<real>(16, -5))), 2, 17)));
        // Four epsilons either way are the whole lag still, at each power of two from 4 to 256.
        for (int frames = 4; frames <= 256; frames *= 2) {
            const auto lag = static_cast<std::uint32_t>(frames);
            EXPECT_TRUE((designs<real, 300>(spec.with_highest(at_run_time(pitch_near<real>(frames, 4))), lag, 300)))
                << frames;
            EXPECT_TRUE((designs<real, 300>(spec.with_lowest(at_run_time(pitch_near<real>(frames, -4))), 2, lag)))
                << frames;
        }
        // Every whole lag of a type is a lowest pitch it has, and a highest: 1 / n rounds, and its
        // reciprocal is not n in every case.
        std::uint32_t kept = 0;
        for (std::uint32_t n = 3; n <= 1019; ++n) {
            const real pitch = at_run_time(real{1}) / static_cast<real>(n);
            kept += designs<real, 1019>(spec.with_lowest(pitch), 2, n) ? 1U : 0U;
            kept += n < 1019 && designs<real, 1019>(spec.with_highest(pitch), n, 1019) ? 1U : 0U;
        }
        EXPECT_EQ(kept, 1017U + 1016U);
        // The detector's own from_spec is its design's.
        const auto detector = usual<real>::from_spec(
            spec.with_lowest(at_run_time(as<real>(0.01))).with_highest(at_run_time(as<real>(0.2))));
        ASSERT_TRUE(detector.has_value());
        EXPECT_EQ(detector->design().shortest(), 5U);
        EXPECT_EQ(detector->design().longest(), 100U);
        EXPECT_TRUE(same(detector->design().threshold(), spec.threshold));
    }

    template <typename S>
    constexpr bool designer_refuses_members() noexcept {
        constexpr yin_spec<S> spec{};
        constexpr S           nan = std::numeric_limits<S>::quiet_NaN();
        constexpr S           inf = std::numeric_limits<S>::infinity();
        constexpr status      why = status::invalid_argument;
        return refuses<S, 300>(spec.with_lowest(as<S>(-0.01)), why)
               && refuses<S, 300>(spec.with_highest(as<S>(-0.01)), why)
               && refuses<S, 300>(spec.with_threshold(as<S>(-0.1)), why) && refuses<S, 300>(spec.with_lowest(nan), why)
               && refuses<S, 300>(spec.with_highest(nan), why) && refuses<S, 300>(spec.with_threshold(nan), why)
               && refuses<S, 300>(spec.with_threshold(S{0}), why) && refuses<S, 300>(spec.with_threshold(S{1}), why)
               && refuses<S, 300>(spec.with_threshold(as<S>(1.5)), why)
               && refuses<S, 300>(spec.with_threshold(inf), why)
               && refuses<S, 300>(spec.with_lowest(as<S>(0.2)).with_highest(as<S>(0.1)), why)
               && refuses<S, 300>(spec.with_lowest(pitch_near<S>(8, 2)).with_highest(pitch_near<S>(8, 0)), why)
               // A lowest above a highest that is given, though it is infinite.
               && refuses<S, 300>(spec.with_lowest(inf).with_highest(as<S>(0.1)), why)
               // The members are asked before the lags: each of these has lags out of range too.
               && refuses<S, 300>(spec.with_highest(as<S>(0.6)).with_threshold(S{0}), why)
               && refuses<S, 300>(spec.with_lowest(as<S>(0.9)).with_highest(as<S>(0.6)), why)
               && refuses<S, 300>(spec.with_lowest(as<S>(0.001)).with_threshold(S{1}), why)
               // The thresholds next to 0 and to 1 are inside.
               && designs<S, 300>(spec.with_threshold(std::numeric_limits<S>::min()), 2, 300)
               && designs<S, 300>(spec.with_threshold(S{1} - std::numeric_limits<S>::epsilon()), 2, 300);
    }

    template <typename S>
    constexpr bool designer_refuses_lags() noexcept {
        constexpr yin_spec<S> spec{};
        constexpr S           inf = std::numeric_limits<S>::infinity();
        constexpr status      why = status::out_of_range;
        return refuses<S, 300>(spec.with_highest(as<S>(0.6)), why)
               && refuses<S, 300>(spec.with_highest(as<S>(0.51)), why)
               && refuses<S, 300>(spec.with_lowest(as<S>(0.5) / S{300}), why)
               && refuses<S, 300>(spec.with_lowest(as<S>(0.0033)), why)
               && refuses<S, 300>(spec.with_lowest(as<S>(0.1)).with_highest(as<S>(0.1)), why)
               && refuses<S, 300>(spec.with_lowest(as<S>(0.5)), why)
               && refuses<S, 300>(spec.with_highest(S{1} / S{300}), why)
               && refuses<S, 300>(spec.with_highest(as<S>(0.003)), why)
               && refuses<S, 3>(spec.with_highest(as<S>(0.3)), why)
               // A lowest above no highest is a range, and an infinite pitch is a lag of 0.
               && designs<S, 300>(spec.with_lowest(as<S>(0.05)), 2, 20) && refuses<S, 300>(spec.with_highest(inf), why)
               && refuses<S, 300>(spec.with_lowest(inf), why)
               && refuses<S, 300>(spec.with_lowest(as<S>(0.01)).with_highest(inf), why)
               // The smallest normal value is a pitch, of a lag no type has.
               && refuses<S, 300>(spec.with_lowest(std::numeric_limits<S>::min()), why);
    }

    /// A pitch above 0 and under the smallest normal value, whose reciprocal can overflow: out of range,
    /// and beside a lowest pitch above it an invalid argument. In a constant expression alone: a
    /// thread that reads a subnormal as zero reads no pitch there, which a test below runs.
    template <typename S>
    constexpr bool designer_refuses_subnormals() noexcept {
        constexpr yin_spec<S> spec{};
        constexpr S           least = std::numeric_limits<S>::denorm_min();
        constexpr S           under = std::numeric_limits<S>::min() / S{2};
        return refuses<S, 300>(spec.with_lowest(least), status::out_of_range)
               && refuses<S, 300>(spec.with_highest(least), status::out_of_range)
               && refuses<S, 300>(spec.with_lowest(under), status::out_of_range)
               && refuses<S, 300>(spec.with_highest(under), status::out_of_range)
               && refuses<S, 300>(spec.with_lowest(as<S>(0.1)).with_highest(least), status::invalid_argument);
    }

    static_assert(designer_refuses_members<float>() && designer_refuses_members<double>(), "invalid_argument");
    static_assert(designer_refuses_lags<float>() && designer_refuses_lags<double>(), "out_of_range");
    static_assert(designer_refuses_subnormals<float>() && designer_refuses_subnormals<double>(), "a subnormal pitch");

    /// The status the detector's own from_spec gives for `spec`, 0 where it makes one.
    template <typename Detector>
    int answer(const typename Detector::spec_type& spec) {
        const auto asked  = Detector::from_spec(spec);
        const auto design = Detector::design_type::from_spec(spec);
        EXPECT_EQ(asked.has_value(), design.has_value());
        if (asked.has_value()) {
            EXPECT_TRUE(design.has_value() && same_bytes(asked->design(), *design));
            return 0;
        }
        EXPECT_TRUE(!design.has_value() && design.error() == asked.error());
        return static_cast<int>(asked.error());
    }

    // What is refused, by the designer and by the detector's own from_spec, at run time; and every
    // other spec of a grid makes a design of its lags.
    // @relation(CTN-YIN-003, scope=function)
    TYPED_TEST(yin_promises, TheDesignerRefusesWhatHasNoLags) {
        using real     = TypeParam;
        using detector = usual<real>;
        const yin_spec<real> spec{at_run_time(real{0}), at_run_time(real{0}), at_run_time(as<real>(0.1))};
        const real           nan     = at_run_time(std::numeric_limits<real>::quiet_NaN());
        const int            invalid = static_cast<int>(status::invalid_argument);
        const int            outside = static_cast<int>(status::out_of_range);
        EXPECT_EQ(answer<detector>(spec), 0);
        EXPECT_EQ(answer<detector>(spec.with_lowest(as<real>(-0.01))), invalid);
        EXPECT_EQ(answer<detector>(spec.with_highest(as<real>(-0.01))), invalid);
        EXPECT_EQ(answer<detector>(spec.with_lowest(nan)), invalid);
        EXPECT_EQ(answer<detector>(spec.with_highest(nan)), invalid);
        EXPECT_EQ(answer<detector>(spec.with_threshold(nan)), invalid);
        EXPECT_EQ(answer<detector>(spec.with_threshold(at_run_time(real{0}))), invalid);
        EXPECT_EQ(answer<detector>(spec.with_threshold(at_run_time(real{1}))), invalid);
        EXPECT_EQ(
            answer<detector>(spec.with_lowest(at_run_time(as<real>(0.2))).with_highest(at_run_time(as<real>(0.1)))),
            invalid);
        EXPECT_EQ(answer<detector>(spec.with_highest(at_run_time(as<real>(0.6))).with_threshold(at_run_time(real{1}))),
                  invalid);
        EXPECT_EQ(answer<detector>(spec.with_highest(at_run_time(as<real>(0.6)))), outside);
        EXPECT_EQ(answer<detector>(spec.with_lowest(at_run_time(as<real>(0.5)) / real{300})), outside);
        EXPECT_EQ(
            answer<detector>(spec.with_lowest(at_run_time(as<real>(0.1))).with_highest(at_run_time(as<real>(0.1)))),
            outside);
        EXPECT_EQ(answer<detector>(spec.with_lowest(at_run_time(as<real>(0.05)))), 0);
        // Pitches at whole lags a to b: a design where 2 <= b < a <= 300, the lags' refusal elsewhere.
        std::uint32_t wrong = 0;
        for (std::uint32_t a = 1; a <= 330; a += 7) {
            for (std::uint32_t b = 1; b <= 330; b += 5) {
                const auto asked = spec.with_lowest(at_run_time(real{1}) / static_cast<real>(a))
                                       .with_highest(real{1} / static_cast<real>(b));
                const bool right =
                    b > a ? refuses<real, 300>(asked, status::invalid_argument)
                          : (b >= 2 && b < a && a <= 300 ? designs<real, 300>(asked, b, a)
                                                         : refuses<real, 300>(asked, status::out_of_range));
                wrong += right ? 0U : 1U;
            }
        }
        EXPECT_EQ(wrong, 0U);
    }

    // The designer's answers in constant expressions are the static assertions above this test; here
    // they are named, so that the trace finds them.
    // @relation(CTN-YIN-002, CTN-YIN-003, scope=function)
    TEST(yin_designer, AnswersInAConstantExpression) {
        EXPECT_TRUE(spec_has_its_defaults<float>() && spec_has_its_defaults<double>());
        EXPECT_TRUE(designer_takes_the_lags<float>() && designer_takes_the_lags<double>());
        EXPECT_TRUE(designer_takes_a_quotient_by_a_whole_lag<float>()
                    && designer_takes_a_quotient_by_a_whole_lag<double>());
        EXPECT_TRUE(four_epsilons_are_the_lag<float>(64) && four_epsilons_are_the_lag<double>(64));
        EXPECT_TRUE(designer_refuses_members<float>() && designer_refuses_members<double>());
        EXPECT_TRUE(designer_refuses_lags<float>() && designer_refuses_lags<double>());
    }

    /// What the designer makes at run time of a pitch under the smallest normal value, as the thread
    /// reads it: out of range where it is above 0, and no pitch where the thread reads it as 0. The
    /// pitch comes through a volatile, so that no compiler answers for the thread. Returns whether
    /// the thread read it as 0.
    template <typename S>
    bool subnormal_pitch_at_run_time(S pitch) {
        volatile S        held = pitch;
        const S           read = held;
        const bool        zero = !(read > S{0});
        const yin_spec<S> spec{};
        if (zero) {
            EXPECT_TRUE((designs<S, 300>(spec.with_lowest(read), 2, 300)));
            EXPECT_TRUE((designs<S, 300>(spec.with_highest(read), 2, 300)));
            EXPECT_TRUE((designs<S, 300>(spec.with_lowest(as<S>(0.1)).with_highest(read), 2, 10)));
        }
        else {
            EXPECT_TRUE((refuses<S, 300>(spec.with_lowest(read), status::out_of_range)));
            EXPECT_TRUE((refuses<S, 300>(spec.with_highest(read), status::out_of_range)));
            EXPECT_TRUE((refuses<S, 300>(spec.with_lowest(as<S>(0.1)).with_highest(read), status::invalid_argument)));
        }
        return zero;
    }

    // A pitch under the smallest normal value, at run time, with the thread's flush-to-zero bits off
    // and on: where the thread holds it, it is refused as in a constant expression; where the thread
    // reads it as zero it is a pitch not given, and the design is the one without it. A target with
    // no such bits runs its one setting twice.
    // @relation(CTN-YIN-003, scope=function)
    TEST(yin_designer, ReadsASubnormalPitchAsItsThreadDoes) {
        for (const bool flush : {false, true}) {
            const catenae_test::flush_to_zero_scope scope(flush);
            unsigned                                zeros = 0;
            zeros += subnormal_pitch_at_run_time(std::numeric_limits<float>::denorm_min()) ? 1U : 0U;
            zeros += subnormal_pitch_at_run_time(std::numeric_limits<float>::min() / 2.0F) ? 1U : 0U;
            zeros += subnormal_pitch_at_run_time(std::numeric_limits<double>::denorm_min()) ? 1U : 0U;
            zeros += subnormal_pitch_at_run_time(std::numeric_limits<double>::min() / 2.0) ? 1U : 0U;
            std::printf("[ measured ] yin, the designer at run time, the thread's flush-to-zero bits %s: %u of 4 "
                        "subnormal pitches read as zero, no pitch given, and the others out of range\n",
                        flush ? "on" : "off", zeros);
        }
    }


    // --- The difference function -----------------------------------------------------------------

    /// The window's sum at `lag` as a state holds it once a hop has ended: each hop's sum there, the
    /// oldest first, the oldest hop's slot the one the next hop's sums go to. The state is read
    /// because nothing public shows a sum: the sum at lag 0 is in no result.
    template <typename Detector>
    typename Detector::input_port::value_type held_sum(const typename Detector::state& st, std::size_t lag) {
        const std::size_t hops  = st.hops.size();
        auto              total = st.hops[st.slot][0][lag];
        for (std::size_t h = 1; h < hops; ++h) {
            total += st.hops[(st.slot + h) % hops][0][lag];
        }
        return total;
    }

    /// Runs a detector of one channel over `x` in calls of `call` frames and, at each hop's end,
    /// compares what it holds at every lag with the model's sums, by their bits, and with the
    /// definition summed in double, within what the format's rounding of a sum of that many terms
    /// can be. The curve is the state's own, read since no result shows it: at lag 1 and above it
    /// holds the window's sums as the detector added them.
    template <typename Detector>
    void holds_the_difference_function(const std::vector<typename Detector::input_port::value_type>& x,
                                       std::size_t                                                   call) {
        using real                    = typename Detector::input_port::value_type;
        constexpr std::size_t hop     = Detector::hop_frames;
        constexpr std::size_t window  = Detector::window_frames;
        constexpr std::size_t longest = yin_support::longest_period<Detector>::value;
        const double          margin =
            2.0 * static_cast<double>(window) * static_cast<double>(std::numeric_limits<real>::epsilon());
        rig<Detector> held(made<Detector>(yin_spec<real>{}));
        std::size_t   wrong = 0;
        std::size_t   far   = 0;
        for (std::size_t at = 0; at + call <= x.size(); at += call) {
            held.analyze(x.data() + at, call);
            if ((at + call) % hop != 0) {
                continue;
            }
            const std::vector<real> expect = yin_support::model_difference(x, at + call, longest, hop, window);
            ASSERT_EQ(expect.size(), longest + 10);
            wrong += bits_of(held_sum<Detector>(held.current(), 0)) != bits_of(expect[0]) ? 1U : 0U;
            for (std::size_t k = 1; k < expect.size(); ++k) {
                const double plain = yin_support::plain_difference(x, at + call, k, window);
                wrong += bits_of(held.current().curve[k]) != bits_of(expect[k]) ? 1U : 0U;
                wrong += bits_of(held_sum<Detector>(held.current(), k)) != bits_of(expect[k]) ? 1U : 0U;
                far += std::fabs(static_cast<double>(expect[k]) - plain) <= margin * plain ? 0U : 1U;
            }
            const double squares = yin_support::plain_difference(x, at + call, 0, window);
            far += std::fabs(static_cast<double>(expect[0]) - squares) <= margin * squares ? 0U : 1U;
        }
        EXPECT_EQ(wrong, 0U) << "sums that are not the model's bits, in calls of " << call;
        EXPECT_EQ(far, 0U) << "sums further from the definition than rounding puts them";
    }

    /// A tone under noise.
    counts rough(std::size_t frames, std::uint32_t seed) {
        return sum(wave(step_of(137, 10), frames, 3), noise(seed, frames, 1024));
    }

    // From the first hop, where the frames before reset count as zero, to windows that are full; a
    // hop of two passes of four frames, one of a pass and a frame, one of a frame, and a window of a
    // single hop; in calls of a hop, where frames go four at a time, and of a frame. The samples
    // have last bits of their own, so that a sum made in another order has other bits.
    // @relation(CTN-YIN-004, scope=function)
    TYPED_TEST(yin_promises, HoldsTheDifferenceFunctionAtEveryLag) {
        using real = TypeParam;
        holds_the_difference_function<small<real>>(fine<real>(rough(160, 3), 1), 8);
        holds_the_difference_function<small<real>>(fine<real>(rough(160, 3), 1), 1);
        holds_the_difference_function<small<real>>(samples<real>(rough(160, 4)), 4);
        holds_the_difference_function<yin<real, 1, 7, 5, 15>>(fine<real>(rough(60, 4), 2), 5);
        holds_the_difference_function<yin<real, 1, 7, 5, 15>>(fine<real>(rough(60, 4), 2), 1);
        holds_the_difference_function<tiny<real>>(fine<real>(rough(24, 5), 3), 1);
        holds_the_difference_function<yin<real, 1, 12, 12, 12>>(fine<real>(rough(60, 6), 4), 12);
        holds_the_difference_function<yin<real, 1, 12, 12, 12>>(fine<real>(rough(60, 6), 4), 3);
    }

#if !defined(CATENAE_TEST_EMULATED)
    // @relation(CTN-YIN-004, scope=function)
    TYPED_TEST(yin_promises, TheUsualDetectorHoldsTheDifferenceFunction) {
        holds_the_difference_function<usual<TypeParam>>(fine<TypeParam>(rough(840, 7), 5), 120);
        holds_the_difference_function<usual<TypeParam>>(fine<TypeParam>(rough(840, 7), 5), 40);
    }
#endif


    // --- The dip, the period and the aperiodicity, against the model -----------------------------

    /// What a comparison with the model has seen: the cases the model met, and the furthest an
    /// aperiodicity lay from the model's, in epsilons.
    struct seen {
        model_tally tally;
        double      furthest = 0.0;
    };

    /// One result against the model's. The period is the model's bits. The aperiodicity is the
    /// model's 1 by its bits where there is no sound or the dip was under its floor, and elsewhere
    /// within two epsilons of the model's, whose depth is by another expression. Two epsilons hide
    /// the order of d''s own arithmetic wherever it moves a depth by a last place and no more: that
    /// order is seen where it sets which lag is the minimum, over curves made for it, and in the pins.
    template <typename S>
    void is_the_models(const yin_result<S>& got, const model_result<S>& expect, seen& so_far, std::size_t index) {
        so_far.tally.add(expect);
        const double apart = yin_support::epsilons_apart(got.aperiodicity, expect.aperiodicity);
        so_far.furthest    = std::max(so_far.furthest, apart);
        EXPECT_EQ(bits_of(got.period), bits_of(expect.period))
            << "result " << index << ": " << got.period << " against the model's " << expect.period;
        EXPECT_LE(apart, 2.0) << "result " << index;
        if (expect.story.silent || expect.story.floored) {
            EXPECT_EQ(bits_of(got.aperiodicity), bits_of(S{1})) << "result " << index;
            EXPECT_EQ(bits_of(got.period), bits_of(S{0})) << "result " << index;
        }
    }

    /// Every result of a detector of one channel over `x` from rest, against the model's.
    template <typename Detector>
    void agrees_with_the_model(const Detector&                                               detector,
                               const std::vector<typename Detector::input_port::value_type>& x, seen& so_far) {
        rig<Detector> held(detector);
        const auto    got = held.results(x);
        ASSERT_EQ(got.size(), x.size() / Detector::hop_frames);
        for (std::size_t i = 0; i < got.size(); ++i) {
            is_the_models(got[i][0], yin_support::model_for(detector, x, (i + 1) * Detector::hop_frames), so_far, i);
        }
    }

    /// Tones, notes and noise for a detector whose longest period is 40 frames: periods between
    /// lags and on them, one under 8 frames, whose reads take a lag below 0, ones about the longest
    /// lag, a period a hair under a lag and a half, where d's own minimum is a lag past the dip,
    /// noise with no dip under any threshold, and silence between notes. Where the walk stops at
    /// the longest lag here, d's own minimum is less than a lag further and a walk that went on
    /// would end at the same 32nd: the stop is held over made curves, further on.
    std::vector<counts> scenes() {
        std::vector<counts> out;
        for (const std::uint32_t tenths : {24U, 31U, 53U, 137U, 396U, 406U, 413U, 440U}) {
            out.push_back(wave(step_of(tenths, 10), 320));
        }
        for (const std::uint32_t hundredths : {849U, 949U, 1149U, 1449U, 2049U, 2345U}) {
            out.push_back(wave(step_of(hundredths, 100), 320, 4));
        }
        out.push_back(wave(step_of(12), 320, 3));
        out.push_back(noise(7, 480));
        out.push_back(sum(wave(step_of(177, 10), 480, 2), noise(11, 480, 2048)));
        out.push_back(sum(wave(step_of(177, 10), 480, 2), noise(11, 480, 700)));
        out.push_back(then(then(wave(step_of(91, 10), 200, 3), wave(step_of(137, 10), 200, 3)), level(0, 160)));
        out.push_back(then(level(12345, 104), wave(step_of(204, 10), 200)));
        return out;
    }

    // Every result from rest, the first ones over windows that are part silence: the dip by step 4's
    // rule, the period by the walk, the five halvings and the parabola, and the aperiodicity, each
    // case the model names met at least once.
    // @relation(CTN-YIN-005, CTN-YIN-006, CTN-YIN-007, CTN-YIN-008, scope=function)
    TYPED_TEST(yin_promises, TakesTheDipAndThePeriodTheModelTakes) {
        using real = TypeParam;
        const std::array<small<real>, 4> detectors{
            made<small<real>>(yin_spec<real>{}), made<small<real>>(usual_spec<real>()),
            made<small<real>>(yin_spec<real>{}.with_lowest(as<real>(0.05)).with_highest(as<real>(0.1))),
            made<small<real>>(yin_spec<real>{}.with_threshold(as<real>(0.35)).with_lowest(as<real>(0.03)))};
        seen          so_far;
        std::uint32_t seed = 0;
        for (const counts& scene : scenes()) {
            for (const small<real>& detector : detectors) {
                agrees_with_the_model(detector, samples<real>(scene), so_far);
            }
            // And with last bits of its own, where a sum's order shows in double too.
            agrees_with_the_model(detectors[seed % 4], fine<real>(scene, seed), so_far);
            ++seed;
        }
        const model_tally& tally = so_far.tally;
        std::printf("[ measured ] yin against its model, %s: %llu results, %llu with a pitch; aperiodicity within %.2f "
                    "epsilons of the model's\n",
                    sizeof(real) == 4 ? "float" : "double", static_cast<unsigned long long>(tally.results),
                    static_cast<unsigned long long>(tally.taken), so_far.furthest);
        EXPECT_GT(tally.taken, 400U);
        EXPECT_GT(tally.silent, 0U);
        EXPECT_GT(tally.no_dip, 0U);   // minima under 1, none under the threshold
        EXPECT_GT(tally.none, 0U);     // no minimum of the range under 1
        EXPECT_GT(tally.passed, 0U);   // a shorter minimum passed over
        EXPECT_GT(tally.bottomed, 0U); // a depth held at 0
        EXPECT_GT(tally.walked, 0U);
        EXPECT_GT(tally.mirrored, 0U);
        EXPECT_GT(tally.shorter, 0U);
        EXPECT_GT(tally.longer, 0U);
        EXPECT_EQ(tally.near, 0U) << "a depth too near the threshold for the model to say which side it is";
    }

#if !defined(CATENAE_TEST_EMULATED)
    // @relation(CTN-YIN-005, CTN-YIN-006, CTN-YIN-007, scope=function)
    TYPED_TEST(yin_promises, TheUsualDetectorTakesWhatTheModelTakes) {
        using real                 = TypeParam;
        const usual<real> detector = made<usual<real>>(usual_spec<real>());
        seen              so_far;
        agrees_with_the_model(detector, samples<real>(wave(step_of(773, 10), 1800)), so_far);
        agrees_with_the_model(detector, fine<real>(wave(step_of(73, 10), 1800, 3), 1), so_far);
        agrees_with_the_model(detector, samples<real>(sum(wave(step_of(2017, 10), 1800, 4), noise(5, 1800, 4096))),
                              so_far);
        agrees_with_the_model(detector, samples<real>(then(wave(step_of(2903, 10), 1200, 2), level(0, 960))), so_far);
        agrees_with_the_model(detector, samples<real>(noise(21, 1200)), so_far);
        EXPECT_GT(so_far.tally.taken, 40U);
        EXPECT_GT(so_far.tally.silent, 0U);
        EXPECT_GT(so_far.tally.no_dip, 0U);
        EXPECT_GT(so_far.tally.mirrored, 0U);
        EXPECT_EQ(so_far.tally.near, 0U);
    }
#endif

    // A wave that repeats exactly every 12 frames: d is 0 at 12, by its bits, so the depth is held
    // at 0, and the period is 12 to within the read's own error.
    // @relation(CTN-YIN-005, CTN-YIN-006, CTN-YIN-007, scope=function)
    TYPED_TEST(yin_promises, ReadsAWaveThatRepeatsExactly) {
        using real = TypeParam;
        rig<small<real>> held(made<small<real>>(usual_spec<real>()));
        const auto       got = held.results(samples<real>(wave(step_of(12), 240, 3)));
        ASSERT_EQ(got.size(), 30U);
        double furthest = 0.0;
        for (std::size_t i = 13; i < got.size(); ++i) { // from the first window with 12 frames before it
            EXPECT_EQ(bits_of(got[i][0].aperiodicity), bits_of(real{0})) << "result " << i;
            furthest = std::max(furthest, std::fabs(static_cast<double>(got[i][0].period) - 12.0));
        }
        std::printf("[ measured ] yin, a wave of exactly 12 frames: the period within %.2e frames of 12\n", furthest);
        EXPECT_LT(furthest, 0.01);
    }

    /// A curve of 26 lags that is 4 at every lag but two: 1 at lag 10 and 0.5 at lag 16.
    template <typename S>
    std::array<S, 27> two_dips() {
        std::array<S, 27> d;
        d.fill(S{4});
        d[0]  = S{0};
        d[10] = S{1};
        d[16] = as<S>(0.5);
        return d;
    }

    // The search over a curve whose numbers are worked by hand, reached in the kernel since no
    // input is known to make this curve. d' is 10/37 at lag 10 between 1 and 44/41, a depth of
    // 0.2698336, and 16/115 at lag 16 between 20/19 and 136/123, a depth of 0.1389433. A read at
    // either dip takes the other among its 16 lags, so the period is the lag to a hundredth of a
    // frame, and with one dip alone, even about its lag, to the format's rounding.
    // @relation(CTN-YIN-005, CTN-YIN-006, CTN-YIN-007, CTN-YIN-008, scope=function)
    TYPED_TEST(yin_promises, SearchesACurveWorkedByHand) {
        using real                   = TypeParam;
        const std::array<real, 27> d = two_dips<real>();
        const auto search = [&d](real floor, std::uint32_t shortest, std::uint32_t longest, double threshold) {
            return catinuum::detail::yin_search<real, 26>(d.data(), floor, shortest, longest,
                                                          static_cast<real>(threshold));
        };
        const double         first  = 0.2698336062262105;
        const double         second = 0.13894325288703202;
        const double         near   = 64.0 * static_cast<double>(std::numeric_limits<real>::epsilon());
        std::array<real, 27> alone  = d;
        alone[16]                   = real{4};
        EXPECT_NEAR(static_cast<double>(
                        catinuum::detail::yin_search<real, 26>(alone.data(), real{0}, 2, 17, as<real>(0.3)).period),
                    10.0, 64.0 * near);
        // The first dip under the threshold, the shortest lag.
        EXPECT_NEAR(static_cast<double>(search(real{0}, 2, 17, 0.3).period), 10.0, 0.01);
        EXPECT_NEAR(static_cast<double>(search(real{0}, 2, 17, 0.3).aperiodicity), first, near);
        // A threshold the first is not under: the second, at its own depth.
        EXPECT_NEAR(static_cast<double>(search(real{0}, 2, 17, 0.2).period), 16.0, 0.01);
        EXPECT_NEAR(static_cast<double>(search(real{0}, 2, 17, 0.2).aperiodicity), second, near);
        // A threshold that is the first dip's own depth, which is not under it: the second.
        const real at_first = search(real{0}, 2, 17, 0.3).aperiodicity;
        const auto equal    = catinuum::detail::yin_search<real, 26>(d.data(), real{0}, 2, 17, at_first);
        EXPECT_NEAR(static_cast<double>(equal.period), 16.0, 0.01);
        EXPECT_NEAR(static_cast<double>(equal.aperiodicity), second, near);
        // One neither is under: no pitch, and the least depth looked at.
        EXPECT_EQ(bits_of(search(real{0}, 2, 17, 0.1).period), bits_of(real{0}));
        EXPECT_NEAR(static_cast<double>(search(real{0}, 2, 17, 0.1).aperiodicity), second, near);
        // A range that starts past the first dip, and one that ends before the second.
        EXPECT_NEAR(static_cast<double>(search(real{0}, 11, 17, 0.3).period), 16.0, 0.01);
        EXPECT_EQ(bits_of(search(real{0}, 2, 15, 0.2).period), bits_of(real{0}));
        EXPECT_NEAR(static_cast<double>(search(real{0}, 2, 15, 0.2).aperiodicity), first, near);
        // A range with neither: no minimum under 1, an aperiodicity of 1.
        EXPECT_EQ(bits_of(search(real{0}, 2, 9, 0.9).period), bits_of(real{0}));
        EXPECT_EQ(bits_of(search(real{0}, 2, 9, 0.9).aperiodicity), bits_of(real{1}));
        EXPECT_EQ(bits_of(search(real{0}, 11, 15, 0.9).aperiodicity), bits_of(real{1}));
        // The floor. The sum over the 26 lags is 97.5, and to the lag after the first dip 41: a floor
        // of 3.74 a lag is under the first and not the second, and one of 3.76 under neither.
        EXPECT_EQ(bits_of(search(as<real>(3.72), 2, 17, 0.3).aperiodicity),
                  bits_of(search(real{0}, 2, 17, 0.3).aperiodicity));
        EXPECT_EQ(bits_of(search(as<real>(3.74), 2, 17, 0.3).period), bits_of(real{0}));
        EXPECT_EQ(bits_of(search(as<real>(3.74), 2, 17, 0.3).aperiodicity), bits_of(real{1}));
        EXPECT_EQ(bits_of(search(as<real>(3.76), 2, 17, 0.9).period), bits_of(real{0}));
        EXPECT_EQ(bits_of(search(as<real>(3.76), 2, 17, 0.9).aperiodicity), bits_of(real{1}));
        // A sum that is not finite: no pitch.
        std::array<real, 27> over = d;
        over[20]                  = std::numeric_limits<real>::infinity();
        EXPECT_EQ(bits_of(catinuum::detail::yin_search<real, 26>(over.data(), real{0}, 2, 17, as<real>(0.3)).period),
                  bits_of(real{0}));
        EXPECT_EQ(
            bits_of(catinuum::detail::yin_search<real, 26>(over.data(), real{0}, 2, 17, as<real>(0.3)).aperiodicity),
            bits_of(real{1}));
    }

    // Where the dip taken is under its floor no longer dip is looked for, though one would pass. The
    // curve is 4 to lag 12 and 8 after it, 1 at lag 10 and 0.5 at lag 16: at a floor of 4 a lag the
    // sum to lag 11, 41, is under its 44, and the sum to lag 17, 77.5, above its 68, where the dip at
    // 16 has a depth of 0.1151.
    // @relation(CTN-YIN-008, scope=function)
    TYPED_TEST(yin_promises, LooksNoFurtherThanADipUnderItsFloor) {
        using real             = TypeParam;
        std::array<real, 27> d = two_dips<real>();
        for (std::size_t k = 13; k < d.size(); ++k) {
            d[k] = k == 16 ? as<real>(0.5) : real{8};
        }
        const auto under = catinuum::detail::yin_search<real, 26>(d.data(), real{4}, 2, 17, as<real>(0.3));
        EXPECT_EQ(bits_of(under.period), bits_of(real{0}));
        EXPECT_EQ(bits_of(under.aperiodicity), bits_of(real{1}));
        // The longer dip is one a search takes where it is the first: the range from lag 11.
        const auto longer = catinuum::detail::yin_search<real, 26>(d.data(), real{4}, 11, 17, as<real>(0.3));
        EXPECT_NEAR(static_cast<double>(longer.period), 16.0, 0.02);
        EXPECT_NEAR(static_cast<double>(longer.aperiodicity), 0.11509846328034831, 1e-6);
    }

    /// A curve of whole numbers for the search, by a draw: rough ones, ones with runs of 0, where d'
    /// stands level, a walk, and two that fall and rise with a period, one of them growing with the lag.
    template <typename S>
    std::vector<S> made_curve(std::uint32_t& word, std::uint32_t run, std::size_t lags) {
        std::vector<S>      d(lags + 1);
        const std::uint32_t kind  = catenae::xorshift32_next(word) % 5;
        std::int32_t        walks = 40;
        for (std::size_t k = 1; k <= lags; ++k) {
            const auto         draw = static_cast<std::int32_t>(catenae::xorshift32_next(word) % 4096);
            const std::int32_t swing =
                32768 - yin_support::arch(step_of(7 + run % 12) * static_cast<std::uint32_t>(k) + 0x40000000U);
            std::int32_t value = 0;
            if (kind == 0) {
                value = draw % 16;
            }
            else if (kind == 1) {
                value = draw % 3 == 0 ? 0 : draw % 9;
            }
            else if (kind == 2) {
                walks += draw % 13 - 6;
                walks = walks < 0 ? -walks : walks;
                value = walks;
            }
            else if (kind == 3) {
                value = swing / 512 + draw % 4;
            }
            else {
                value = swing / 64 * static_cast<std::int32_t>(k) / 8 + draw % 32;
            }
            d[k] = static_cast<S>(value);
        }
        return d;
    }

    // The kernel's search against the model's over 6,000 made curves, since no input is known to
    // make a curve whose d' stands level at a minimum, and few make a dip under its floor: ranges,
    // thresholds and floors by a draw. The period is the model's bits, the aperiodicity within two
    // epsilons.
    // @relation(CTN-YIN-005, CTN-YIN-006, CTN-YIN-007, CTN-YIN-008, scope=function)
    TYPED_TEST(yin_promises, TheSearchIsTheModelsOverMadeCurves) {
        using real                     = TypeParam;
        constexpr std::size_t     lags = 33;
        const std::array<real, 5> thresholds{as<real>(0.1), as<real>(0.2), as<real>(0.35), as<real>(0.6),
                                             as<real>(0.9)};
        constexpr real            epsilon = std::numeric_limits<real>::epsilon();
        std::uint32_t             word    = 12345;
        seen                      so_far;
        for (std::uint32_t run = 0; run < 6000; ++run) {
            const std::vector<real> d        = made_curve<real>(word, run, lags);
            const std::uint32_t     shortest = 2 + catenae::xorshift32_next(word) % 6;
            const std::uint32_t     longest  = shortest + 1 + catenae::xorshift32_next(word) % (24 - shortest);
            const real              limit    = thresholds[catenae::xorshift32_next(word) % 5];
            // One window in four has a sum of squares that puts the floor about the curve's own size.
            const std::uint32_t loud   = catenae::xorshift32_next(word) % 64;
            const real          energy = loud < 16 ? static_cast<real>(loud) / (real{64} * epsilon * epsilon) : real{1};
            const real          floor =
                real{64} * epsilon * epsilon * energy + real{128} * real{48} * std::numeric_limits<real>::min();
            const auto expect = yin_support::model_search(d, energy, 48, model_design<real>{shortest, longest, limit});
            const auto got    = catinuum::detail::yin_search<real, lags>(d.data(), floor, shortest, longest, limit);
            if (expect.story.near) {
                continue;
            }
            is_the_models(yin_result<real>{got.period, got.aperiodicity}, expect, so_far, run);
        }
        const model_tally& tally = so_far.tally;
        EXPECT_GT(tally.results, 5900U);
        EXPECT_GT(tally.taken, 2000U);
        EXPECT_GT(tally.level, 100U); // a minimum level with the lag before it
        EXPECT_GT(tally.silent, 100U);
        EXPECT_GT(tally.floored, 10U);
        EXPECT_GT(tally.beyond, 0U); // with a longer dip that would have passed
        EXPECT_GT(tally.passed, 500U);
        EXPECT_GT(tally.no_dip, 500U);
        EXPECT_GT(tally.none, 100U);
        EXPECT_GT(tally.walked, 10U);
        EXPECT_GT(tally.mirrored, 500U);
    }

    /// A curve whose d' is one number at the lags `lag` - 1 and `lag`, exactly: `before` at each lag
    /// short of the two and `at`, less than `before`, at the first of them, each times the count
    /// that makes the second lag's value whole; and four times the sum to the first at every lag
    /// after, where d' is above both. With S the sum to the first before that count, d' is
    /// (`lag` - 1) `at` / S at both. Every value, every sum and every product of a value with its
    /// lag is a whole number under 2^24, so exact in either format.
    template <typename S>
    std::vector<S> level_pair(std::uint32_t lag, std::uint32_t before, std::uint32_t at, std::size_t lags) {
        const std::uint32_t sum   = (lag - 2) * before + at;
        const std::uint32_t scale = lag * sum - (lag - 1) * at;
        std::vector<S>      d(lags + 1);
        for (std::size_t k = 1; k <= lags; ++k) {
            std::uint32_t value = 4 * sum * scale;
            if (k + 1 < lag) {
                value = before * scale;
            }
            else if (k + 1 == lag) {
                value = at * scale;
            }
            else if (k == lag) {
                value = (lag - 1) * at * sum;
            }
            d[k] = static_cast<S>(value);
        }
        return d;
    }

    /// What the curves of two lags with one d' showed.
    struct level_pairs {
        std::size_t curves  = 0;
        std::size_t unequal = 0; ///< the product taken first did not give one number at the two lags
        std::size_t lower   = 0; ///< the quotient times the lag was less at the first lag than at the second
        std::size_t higher  = 0; ///< and greater
    };

    /// d' at the two lags of a curve of `level_pair` in the requirement's order, the quotient and
    /// then the product, and with the product taken first, which rounds the one number once.
    template <typename S>
    void orders_of(const std::vector<S>& d, std::uint32_t lag, level_pairs& found) {
        S sum{};
        for (std::uint32_t k = 1; k < lag; ++k) {
            sum += d[k];
        }
        const S first  = d[lag - 1] / sum * static_cast<S>(lag - 1);
        const S second = d[lag] / (sum + d[lag]) * static_cast<S>(lag);
        ++found.curves;
        found.unequal += bits_of(d[lag - 1] * static_cast<S>(lag - 1) / sum)
                                 != bits_of(d[lag] * static_cast<S>(lag) / (sum + d[lag]))
                             ? 1U
                             : 0U;
        found.lower += first < second ? 1U : 0U;
        found.higher += first > second ? 1U : 0U;
    }

    // d' is d over the running sum, and that quotient times the lag, in that order. The curves are
    // made, and searched in the kernel, since no input is known to give two lags one d'. At two
    // lags next to each other d' is one number exactly, under the d' before them and the d' after.
    // Were the product taken first, each lag's d' would be that number rounded once, the two equal
    // and the second lag the minimum. The quotient rounds by itself at each lag, so the two can
    // differ in a last place: where the first is the lower, the first lag is the minimum, with a
    // depth of its own that is nowhere near the second's. Each result is the model's, which takes
    // the requirement's order.
    // @relation(CTN-YIN-005, scope=function)
    TYPED_TEST(yin_promises, DPrimeIsTheQuotientTimesTheLag) {
        using real                     = TypeParam;
        constexpr std::size_t    lags  = 33;
        const real               floor = real{128} * real{48} * std::numeric_limits<real>::min();
        const model_design<real> design{2, 20, as<real>(0.9)};
        level_pairs              found;
        seen                     so_far;
        for (std::uint32_t lag = 3; lag <= 12; ++lag) {
            for (std::uint32_t before = 2; before <= 9; ++before) {
                for (std::uint32_t at = 1; at < before; ++at) {
                    const std::vector<real> d = level_pair<real>(lag, before, at, lags);
                    orders_of(d, lag, found);
                    const auto expect = yin_support::model_search(d, real{0}, 48, design);
                    const auto got    = catinuum::detail::yin_search<real, lags>(d.data(), floor, design.shortest,
                                                                                 design.longest, design.threshold);
                    if (!expect.story.near) {
                        is_the_models(yin_result<real>{got.period, got.aperiodicity}, expect, so_far, found.curves);
                    }
                }
            }
        }
        std::printf("[ measured ] yin, %s: of %llu curves with one d' at two lags, the quotient times the lag is the "
                    "lower at the first lag in %llu and the higher in %llu\n",
                    sizeof(real) == 4 ? "float" : "double", static_cast<unsigned long long>(found.curves),
                    static_cast<unsigned long long>(found.lower), static_cast<unsigned long long>(found.higher));
        EXPECT_EQ(found.curves, 360U);
        EXPECT_EQ(found.unequal, 0U);
        EXPECT_GT(found.lower, 20U);
        EXPECT_GT(found.higher, 20U);
        EXPECT_GT(so_far.tally.results, 340U);
        EXPECT_GT(so_far.tally.taken, 200U);
    }

    /// A curve for the place alone: level but for its last bits, so that rounding sets which read is
    /// lower and two reads can be equal; one that only rises, faster with the lag, where the
    /// halvings run to the shorter lag and the last parabola's lowest point lies past its reads; or
    /// one that only falls, by 10 a lag, where the walk meets the longest lag with d less at every
    /// lag after it.
    template <typename S>
    std::vector<S> level_curve(std::uint32_t& word, std::uint32_t run, std::size_t lags) {
        std::vector<S>      d(lags + 1);
        const std::uint32_t kind = run % 6;
        const S             base = static_cast<S>(1000003 + catenae::xorshift32_next(word) % 7000000);
        for (std::size_t k = 1; k <= lags; ++k) {
            const auto draw = static_cast<S>(catenae::xorshift32_next(word) % 3);
            const auto lag  = static_cast<S>(k);
            if (kind == 0) {
                d[k] = base;
            }
            else if (kind == 1) {
                d[k] = base + draw;
            }
            else if (kind == 2) {
                d[k] = base + draw * base * std::numeric_limits<S>::epsilon();
            }
            else if (kind == 3) {
                d[k] = base * (S{1} + lag * std::numeric_limits<S>::epsilon());
            }
            else if (kind == 4) {
                d[k] = lag * lag * lag + draw;
            }
            else {
                d[k] = base - S{10} * lag;
            }
        }
        return d;
    }

    // The place from a lag, reached in the kernel: the search hands it only dips, and no dip is
    // known whose reads either side are equal, whose last three reads do not bend upward, or whose
    // last parabola's lowest point is more than a 64th of a lag off. Over level curves, rising ones
    // and falling ones each happens, and the place is the model's bits: to the shorter lag where
    // the two reads are equal, the middle read's place where the three do not bend upward, held at
    // a 64th, and from the longest lag where the curve falls past it, a lag and more short of
    // where a walk that went on would stand.
    // @relation(CTN-YIN-006, scope=function)
    TYPED_TEST(yin_promises, ThePlaceIsTheModelsWhereReadsAreEqualOrDoNotBend) {
        using real                      = TypeParam;
        constexpr std::size_t   lags    = 49;
        constexpr std::uint32_t longest = 40;
        std::uint32_t           word    = 99;
        model_tally             tally;
        std::size_t             wrong = 0;
        for (std::uint32_t run = 0; run < 6000; ++run) {
            const std::vector<real> d   = level_curve<real>(word, run, lags);
            const std::uint32_t     dip = 2 + catenae::xorshift32_next(word) % 30;
            model_result<real>      expect{real{0}, real{0}, {}};
            expect.story.taken = true;
            expect.period      = yin_support::model_place(d, dip, longest, expect.story);
            tally.add(expect);
            wrong +=
                bits_of(catinuum::detail::yin_place<real>(d.data(), dip, longest)) != bits_of(expect.period) ? 1U : 0U;
        }
        EXPECT_EQ(wrong, 0U);
        EXPECT_GT(tally.tied, 100U);
        EXPECT_GT(tally.flat, 20U);
        EXPECT_GT(tally.held, 20U);
        EXPECT_GT(tally.shorter, 1000U);
        EXPECT_GT(tally.longer, 1000U);
        EXPECT_GT(tally.walked, 100U);
        EXPECT_GT(tally.stopped, 900U); // every curve that falls
        EXPECT_GT(tally.mirrored, 100U);
    }

    /// A curve of 40 lags that is 4096 to lag 7, steps down to 256 at lag 8 and falls from there by
    /// 2 a lag to lag 35, and is 4096 again after it.
    template <typename S>
    std::array<S, 41> stepped_down() {
        std::array<S, 41> d;
        d.fill(S{4096});
        d[0] = S{0};
        for (std::size_t k = 8; k <= 35; ++k) {
            d[k] = static_cast<S>(256 - 2 * (static_cast<int>(k) - 8));
        }
        return d;
    }

    // The walk stops at the design's longest lag. The curve is made, and searched in the kernel, so
    // that the place can be worked by hand. d' is 1 to lag 7, 2048/28928 at lag 8 and 2286/29182 at
    // lag 9, above it: a dip at lag 8 whose depth is held at 0, under any threshold, while d goes on
    // falling to lag 35. With the longest lag at 16 to 24 every read of the place is of the falling
    // line alone, so each of the five halvings moves to the longer lag and the place ends within a
    // 64th of a lag of 31/32 past the longest lag; a walk that went on would end a lag or more past
    // that. Each is the model's, too.
    // @relation(CTN-YIN-006, scope=function)
    TYPED_TEST(yin_promises, StopsItsWalkAtTheDesignsLongestLag) {
        using real                   = TypeParam;
        const std::array<real, 41> d = stepped_down<real>();
        const std::vector<real>    curve(d.begin(), d.end());
        seen                       so_far;
        for (std::uint32_t longest = 16; longest <= 24; ++longest) {
            // The floor of a window of 48 frames whose sum of squares is 0, as the model makes it.
            const real floor = real{128} * real{48} * std::numeric_limits<real>::min();
            const auto got   = catinuum::detail::yin_search<real, 40>(d.data(), floor, 2, longest, as<real>(0.1));
            const auto expect =
                yin_support::model_search(curve, real{0}, 48, model_design<real>{2, longest, as<real>(0.1)});
            const auto past = static_cast<double>(got.period) - static_cast<double>(longest);
            EXPECT_GT(past, 30.5 / 32.0 - 1e-6) << "the longest lag " << longest;
            EXPECT_LT(past, 31.5 / 32.0 + 1e-6) << "the longest lag " << longest;
            EXPECT_EQ(bits_of(got.aperiodicity), bits_of(real{0}));
            is_the_models(yin_result<real>{got.period, got.aperiodicity}, expect, so_far, longest);
        }
        EXPECT_EQ(so_far.tally.stopped, 9U);
        EXPECT_EQ(so_far.tally.walked, 9U);
        EXPECT_EQ(so_far.tally.bottomed, 9U);
    }

#if !defined(CATENAE_TEST_EMULATED)
    // The longest type there is, of 2^17 frames, in float. A period counts 32nds of a lag, and float
    // holds them that far with the half step past the last: over a curve that goes on falling past
    // the longest lag the period ends above that lag and under the lag after it. And the designer
    // gives a pitch of 1 / n the lag n at every n the type has, as a lowest pitch and as a highest.
    // The curve is handed to the search itself, since no input fills a window of that length in the
    // time a test has.
    // @relation(CTN-YIN-001, CTN-YIN-002, CTN-YIN-009, scope=function)
    TEST(yin_type, TheLongestTypeHoldsItsLagsAndItsRange) {
        constexpr std::size_t longest = std::size_t{1} << 17U;
        constexpr std::size_t lags    = longest + 9;
        using design_type             = catinuum::yin_design<float, longest>;

        static std::array<float, lags + 1> d; // half a megabyte, so not on the stack
        d.fill(1e12F);
        d[0] = 0.0F;
        for (std::size_t k = 8; k <= lags; ++k) {
            d[k] = 64.0F * static_cast<float>(longest + 20 - k);
        }
        const auto whole = design_type::from_spec(yin_spec<float>{});
        ASSERT_TRUE(whole.has_value());
        ASSERT_EQ(whole->longest(), longest);
        const auto got = catinuum::detail::yin_search<float, lags>(d.data(), 0.0F, whole->shortest(), whole->longest(),
                                                                   whole->threshold());
        EXPECT_GT(got.period, static_cast<float>(longest));
        EXPECT_LT(got.period, static_cast<float>(longest + 1));

        std::uint32_t wrong = 0;
        for (std::uint32_t n = 3; n <= longest; ++n) {
            const float pitch = 1.0F / static_cast<float>(n);
            const auto  low   = design_type::from_spec(yin_spec<float>{}.with_lowest(pitch));
            wrong += low.has_value() && low->longest() == n ? 0U : 1U;
            if (n < longest) {
                const auto high = design_type::from_spec(yin_spec<float>{}.with_highest(pitch));
                wrong += high.has_value() && high->shortest() == n ? 0U : 1U;
            }
        }
        EXPECT_EQ(wrong, 0U);
        std::printf("[ measured ] yin, a longest period of 2^17 frames in float: a period of %.6f over a curve that "
                    "falls past it, and %u of its lags not their pitch's\n",
                    static_cast<double>(got.period), static_cast<unsigned>(wrong));
    }

    /// The interval between two periods, in cents, without the maths library's logarithm: the first
    /// term of its series, right to a part in a million of intervals this small.
    double cents_between(double a, double b) {
        return 1200.0 / 0.6931471805599453 * (a - b) / b;
    }

    // The usual detector in float beside the one in double, over the same samples, given to the
    // detector itself: tones clean and under noise 30 dB down. They never part on whether there is a
    // pitch. Their periods lie within 0.0002 cents of each other and their aperiodicities within
    // 4.66e-9, the same on every target since no sample here is made by the maths library, and each
    // bound is ten times that. The 0.013 cents the requirement quotes is of other sounds, in noise
    // and gliding and behind the chain.
    // @relation(CTN-YIN-006, scope=function)
    TEST(yin_formats, FloatReadsWhatDoubleReads) {
        const usual<float>  single  = made<usual<float>>(usual_spec<float>());
        const usual<double> twice   = made<usual<double>>(usual_spec<double>());
        double              cents   = 0.0;
        double              depth   = 0.0;
        std::size_t         parted  = 0;
        std::size_t         pitched = 0;
        for (std::uint32_t tone = 0; tone < 24; ++tone) {
            const std::uint32_t period = 61 + 113 * tone; // tenths of a frame: 6.1 to 266 frames
            const counts        clean  = wave(step_of(period, 10), 1200, 1 + tone % 4);
            const counts        heard  = tone % 2 == 0 ? clean : sum(clean, noise(tone, 1200, 16384));
            rig<usual<float>>   low(single);
            rig<usual<double>>  high(twice);
            const auto          a = low.results(samples<float>(heard));
            const auto          b = high.results(samples<double>(heard));
            for (std::size_t i = 6; i < a.size(); ++i) { // the windows that are all tone
                const bool has = a[i][0].period > 0.0F;
                parted += has != (b[i][0].period > 0.0) ? 1U : 0U;
                pitched += has ? 1U : 0U;
                depth = std::max(depth, std::fabs(static_cast<double>(a[i][0].aperiodicity) - b[i][0].aperiodicity));
                if (has && b[i][0].period > 0.0) {
                    cents =
                        std::max(cents, std::fabs(cents_between(static_cast<double>(a[i][0].period), b[i][0].period)));
                }
            }
        }
        std::printf(
            "[ measured ] yin, float against double over 24 tones: %llu results with a pitch, the period within "
            "%.5f cents, the aperiodicity within %.2e\n",
            static_cast<unsigned long long>(pitched), cents, depth);
        EXPECT_EQ(parted, 0U);
        EXPECT_GT(pitched, 90U);
        EXPECT_LT(cents, 0.002);
        EXPECT_LT(depth, 5e-8);
    }
#endif


    // --- No pitch --------------------------------------------------------------------------------

    /// A ripple that repeats every 6 frames under a constant `base`, a count of the ripple half an
    /// epsilon of 1/4: its samples are exact from 1/4 to 1/2, and the floor grows with `base` while
    /// the ripple's own sums stand still.
    template <typename S>
    std::vector<S> rippled(S base, std::size_t frames) {
        constexpr std::array<int, 6> ripple{0, 6, 10, 6, 0, -4};
        std::vector<S>               x(frames);
        for (std::size_t n = 0; n < frames; ++n) {
            x[n] = base + static_cast<S>(ripple[n % 6]) * (std::numeric_limits<S>::epsilon() / S{2});
        }
        return x;
    }

    // A ripple a few of the last bits deep under a constant that grows by 1024ths from 1/4 to 1/2:
    // read as itself under the smaller constants, and under the larger first with its dip under the
    // floor for its lags, where a longer dip at twice the lag would pass and is not looked for, and
    // then with the whole sum under its floor. Each result is the model's.
    // @relation(CTN-YIN-008, scope=function)
    TYPED_TEST(yin_promises, HasNoPitchWhereTheSumsAreUnderTheirFloor) {
        using real                 = TypeParam;
        const small<real> detector = made<small<real>>(yin_spec<real>{});
        seen              so_far;
        for (int step = 0; step < 256; ++step) {
            const std::vector<real> x = rippled(as<real>(0.25) + static_cast<real>(step) / real{1024}, 104);
            rig<small<real>>        held(detector);
            const auto              got = held.results(x);
            ASSERT_EQ(got.size(), 13U);
            is_the_models(got[12][0], yin_support::model_for(detector, x, 104), so_far, static_cast<std::size_t>(step));
        }
        EXPECT_GT(so_far.tally.taken, 100U);
        EXPECT_GT(so_far.tally.floored, 5U);
        EXPECT_GT(so_far.tally.beyond, 5U);
        EXPECT_GT(so_far.tally.silent, 50U);
    }

    /// Whether a result is no pitch at an aperiodicity of 1.
    template <typename S>
    bool is_none(const yin_result<S>& result) {
        return bits_of(result.period) == bits_of(S{0}) && bits_of(result.aperiodicity) == bits_of(S{1});
    }

    /// 2 to the power -`power`, by halvings alone.
    template <typename S>
    S halved(int power) {
        S out{1};
        for (int n = 0; n < power; ++n) {
            out *= as<S>(0.5);
        }
        return out;
    }

    // A tone of 9.1 frames at levels about the square root of 128 of the format's smallest normal
    // value, 2 to the power -59.5 in float, eight to the octave over eight octaves: squares that
    // underflow lose what the floor's second term stands for, so the tone is read as itself at the
    // larger levels and has no pitch at the smaller, and each result is the model's, whose floor is
    // written again from the requirement.
    // @relation(CTN-YIN-008, scope=function)
    TYPED_TEST(yin_promises, HasNoPitchWhereSquaresUnderflow) {
        using real                 = TypeParam;
        const small<real> detector = made<small<real>>(yin_spec<real>{});
        const counts      tone     = wave(step_of(91, 10), 104, 3);
        const int         middle   = (1 - std::numeric_limits<real>::min_exponent - 7) / 2;
        seen              so_far;
        std::size_t       index = 0;
        for (int power = middle - 4; power <= middle + 4; ++power) {
            for (std::int32_t by = 8; by < 16; ++by) {
                const std::vector<real> x =
                    samples<real>(scaled(tone, by, 16), yin_support::unit * halved<double>(power));
                rig<small<real>> held(detector);
                const auto       got = held.results(x);
                ASSERT_EQ(got.size(), 13U);
                is_the_models(got[12][0], yin_support::model_for(detector, x, 104), so_far, index);
                // Four octaves above, the tone; three below, nothing.
                EXPECT_TRUE(power != middle - 4 || got[12][0].period > real{9}) << by;
                EXPECT_TRUE(power < middle + 3 || is_none(got[12][0])) << by;
                ++index;
            }
        }
        EXPECT_GT(so_far.tally.taken, 20U);
        EXPECT_GT(so_far.tally.silent + so_far.tally.floored, 20U);
    }

    /// The last result of a detector of one channel over `x` from rest.
    template <typename Detector>
    yin_result<typename Detector::input_port::value_type>
    last_result(const Detector& detector, const std::vector<typename Detector::input_port::value_type>& x) {
        rig<Detector> held(detector);
        const auto    got = held.results(x);
        return got.empty() ? yin_result<typename Detector::input_port::value_type>{} : got.back()[0];
    }

    // The floor is of the window's own sum of squares, to its last bits. The constant under the
    // ripple is 1/4 and a count of units in its last place, and a search by halves finds the count
    // at which the ripple is last read, where its sum and its floor are a few last bits apart: over
    // the 100 counts either side of it every result is the model's, and both kinds are among them.
    // The hops of a window hold different phases of the ripple, so a floor of one hop's squares, or
    // of the frames the lags reach back to, is another by more than those bits.
    // @relation(CTN-YIN-008, scope=function)
    TYPED_TEST(yin_promises, TheFloorIsOfTheWindowsSumOfSquares) {
        using real                 = TypeParam;
        const small<real> detector = made<small<real>>(yin_spec<real>{});
        const real        last     = std::numeric_limits<real>::epsilon() / real{4};
        const auto        under    = [last](std::uint64_t count) {
            return rippled(as<real>(0.25) + static_cast<real>(count) * last, 104);
        };
        const auto read = [&detector, &under](std::uint64_t count) {
            return last_result(detector, under(count)).period > real{0};
        };
        std::uint64_t low  = 0;
        std::uint64_t high = (std::uint64_t{1} << (std::numeric_limits<real>::digits - 1)) - 256;
        ASSERT_TRUE(read(low));
        ASSERT_FALSE(read(high));
        while (high - low > 1) {
            const std::uint64_t middle  = low + (high - low) / 2;
            (read(middle) ? low : high) = middle;
        }
        seen        so_far;
        std::size_t index = 0;
        for (std::uint64_t count = low - 100; count <= low + 100; ++count) {
            const std::vector<real> x = under(count);
            is_the_models(last_result(detector, x), yin_support::model_for(detector, x, 104), so_far, index);
            ++index;
        }
        EXPECT_GT(so_far.tally.taken, 20U);
        EXPECT_GT(so_far.tally.floored, 20U);
    }

    // Digital silence and a constant have no pitch once the frames a result rests on hold nothing
    // else; and a window with a NaN, an infinity or a sample whose square overflows in it has none.
    // @relation(CTN-YIN-008, scope=function)
    TYPED_TEST(yin_promises, HasNoPitchInSilenceAConstantOrAWindowThatIsNotFinite) {
        using real                     = TypeParam;
        const small<real>     detector = made<small<real>>(usual_spec<real>());
        constexpr std::size_t rests    = rests_on<small<real>>(); // 97 frames
        const counts          tone     = wave(step_of(137, 10), 208, 2);
        ASSERT_GT(last_result(detector, samples<real>(tone)).period, real{13});
        for (const std::int32_t held : {0, 12345, -32768}) {
            // 104 frames on, 13 hops, the 97 frames hold the constant alone.
            EXPECT_TRUE(is_none(last_result(detector, samples<real>(then(tone, level(held, 104)))))) << held;
        }
        EXPECT_TRUE(is_none(last_result(detector, samples<real>(level(0, 104)))));
        EXPECT_TRUE(is_none(last_result(detector, samples<real>(level(777, 104)))));
        // One sample that is not finite, or whose square is not, anywhere in the frames a result rests on.
        const real huge = std::numeric_limits<real>::max() / real{4};
        for (const real bad : {std::numeric_limits<real>::quiet_NaN(), std::numeric_limits<real>::infinity(),
                               -std::numeric_limits<real>::infinity(), huge}) {
            for (const std::size_t back : {std::size_t{1}, std::size_t{48}, std::size_t{49}, rests}) {
                std::vector<real> x = samples<real>(tone);
                x[x.size() - back]  = bad;
                EXPECT_TRUE(is_none(last_result(detector, x))) << "a sample " << back << " frames back";
            }
        }
    }


    // --- Any input -------------------------------------------------------------------------------

    /// A sample of any bits at all.
    template <typename S>
    S any_bits(std::uint32_t& word) {
        std::uint64_t bits = catenae::xorshift32_next(word);
        bits               = (bits << 32U) | catenae::xorshift32_next(word);
        S out{};
        std::memcpy(&out, &bits, sizeof(S));
        return out;
    }

    /// 2 to a power between the format's least and largest exponents, by multiplies alone.
    template <typename S>
    S power_of_two(std::uint32_t& word) {
        const int reach = std::numeric_limits<S>::max_exponent + 20;
        const int power =
            static_cast<int>(catenae::xorshift32_next(word) % static_cast<std::uint32_t>(2 * reach)) - reach;
        S out{1};
        for (int n = 0; n < (power < 0 ? -power : power); ++n) {
            out *= power < 0 ? as<S>(0.5) : S{2};
        }
        return out;
    }

    /// One call's frames of input that no caller means to give: any bits, a tone or noise at a wild
    /// level, a clean tone with a sample of any bits in it, a constant, and a clean tone. The tone's
    /// phase moves by `step` a frame.
    template <typename S>
    void odd_frames(std::uint32_t& word, std::uint32_t kind, std::uint32_t step, std::uint32_t& phase,
                    std::vector<S>& out) {
        const S           scale = kind == 1 || kind == 2 ? power_of_two<S>(word) : S{1};
        const std::size_t bad   = kind == 4 ? catenae::xorshift32_next(word) % (4 * out.size()) : out.size();
        for (std::size_t n = 0; n < out.size(); ++n) {
            phase += step;
            const auto tone  = static_cast<S>(yin_support::arch(phase)) * static_cast<S>(yin_support::unit);
            const auto noisy = static_cast<S>(catenae::xorshift32_centred(word)) * static_cast<S>(0x1p-24);
            if (kind == 0 || n == bad) {
                out[n] = any_bits<S>(word);
            }
            else if (kind == 5) {
                out[n] = as<S>(0.37);
            }
            else {
                out[n] = (kind == 2 ? noisy : tone) * scale;
            }
        }
    }

    /// What a run over odd input found.
    struct odd_results {
        std::size_t results = 0;
        std::size_t pitched = 0;
        std::size_t wrong   = 0;
    };

    /// Whether a result is one the detector's promise of any input allows under `design`.
    template <typename S, typename Design>
    bool is_allowed(const yin_result<S>& result, const Design& design) {
        const bool finite  = result.period - result.period <= S{0} && result.aperiodicity - result.aperiodicity <= S{0};
        const bool pitched = result.period > S{0};
        const bool placed  = result.period > static_cast<S>(design.shortest()) - S{1}
                            && result.period < static_cast<S>(design.longest()) + S{1};
        const bool ranged = result.aperiodicity >= S{0} && result.aperiodicity <= S{1};
        const bool none   = bits_of(result.period) == bits_of(S{0});
        return finite && ranged && (none || (pitched && placed && result.aperiodicity < design.threshold()));
    }

    /// `calls` calls of `call` frames of odd input into one state, never reset, the kind of input
    /// and the tone's period, from 2 frames to past the type's longest, kept for a few calls at a
    /// time and the design changed among three with them: each result is one the promise allows.
    template <typename Detector>
    odd_results takes_any_input(std::size_t calls, std::size_t call, std::uint32_t seed) {
        using real = typename Detector::input_port::value_type;
        const std::array<Detector, 3> designs{
            made<Detector>(yin_spec<real>{}), made<Detector>(yin_spec<real>{}.with_threshold(as<real>(0.5))),
            made<Detector>(yin_spec<real>{}.with_highest(as<real>(0.4)).with_threshold(as<real>(0.05)))};
        rig<Detector>     held(designs[0]);
        std::vector<real> in(call);
        std::uint32_t     word  = catenae::xorshift32_start(seed, 0);
        std::uint32_t     phase = 0;
        std::uint32_t     kind  = 6;
        std::uint32_t     step  = step_of(5, 2);
        const auto        reach = static_cast<std::uint32_t>(12 * yin_support::longest_period<Detector>::value - 19);
        odd_results       found;
        for (std::size_t n = 0; n < calls; ++n) {
            if (catenae::xorshift32_next(word) % 8 == 0) {
                kind = catenae::xorshift32_next(word) % 9; // 6 and above: a clean tone
                step = step_of(20 + catenae::xorshift32_next(word) % reach, 10);
                held.detector().set_design(designs[catenae::xorshift32_next(word) % 3].design());
            }
            odd_frames(word, kind, step, phase, in);
            const std::uint32_t before = held.ready();
            held.analyze(in.data(), call);
            if (held.ready() != before) {
                ++found.results;
                found.pitched += held.latest()[0].period > real{0} ? 1U : 0U;
                found.wrong += is_allowed(held.latest()[0], held.detector().design()) ? 0U : 1U;
            }
        }
        return found;
    }

    // @relation(CTN-YIN-009, scope=function)
    TYPED_TEST(yin_promises, GivesAResultInItsRangesForAnyInput) {
        using real              = TypeParam;
        const odd_results least = takes_any_input<tiny<real>>(6000, 1, 5);
        EXPECT_EQ(least.wrong, 0U);
        EXPECT_EQ(least.results, 6000U);
        EXPECT_GT(least.pitched, 50U);
        const odd_results little = takes_any_input<small<real>>(3200, 5, 6);
        EXPECT_EQ(little.wrong, 0U);
        EXPECT_EQ(little.results, 2000U);
        EXPECT_GT(little.pitched, 100U);
    }

#if !defined(CATENAE_TEST_EMULATED)
    // @relation(CTN-YIN-009, scope=function)
    TYPED_TEST(yin_promises, TheUsualDetectorGivesAResultInItsRangesForAnyInput) {
        const odd_results found = takes_any_input<usual<TypeParam>>(6000, 40, 7);
        EXPECT_EQ(found.wrong, 0U);
        EXPECT_EQ(found.results, 2000U);
        EXPECT_GT(found.pitched, 100U);
    }
#endif

    /// The periods furthest outside a design's lags that a detector reads of tones about them.
    struct outside_lags {
        double below = 0.0; ///< the least period read, less the shortest lag
        double above = 0.0; ///< the greatest, less the longest
    };

    /// Tones by hundredths of a frame from two lags under `from` to two over `to`, each read once
    /// its window is full.
    template <typename Detector>
    outside_lags reads_about(const Detector& detector, std::uint32_t from, std::uint32_t to) {
        using real = typename Detector::input_port::value_type;
        outside_lags found{1.0, -1.0};
        for (std::uint32_t hundredths = (from - 2) * 100; hundredths <= (to + 2) * 100; hundredths += 3) {
            const auto got =
                last_result(detector, samples<real>(wave(step_of(hundredths, 100), 2 * rests_on<Detector>())));
            EXPECT_TRUE(is_allowed(got, detector.design())) << "a tone of " << hundredths << " hundredths of a frame";
            if (got.period > real{0}) {
                found.below = std::min(found.below, static_cast<double>(got.period) - static_cast<double>(from));
                found.above = std::max(found.above, static_cast<double>(got.period) - static_cast<double>(to));
            }
        }
        return found;
    }

    // A period can lie outside the lags asked for, by less than a lag: tones about the ends of a
    // range of 10 to 20 frames are read from under 10 frames and to over 20.
    // @relation(CTN-YIN-009, scope=function)
    TYPED_TEST(yin_promises, ReadsAPeriodLessThanALagOutsideItsRange) {
        using real = TypeParam;
        const small<real> detector =
            made<small<real>>(yin_spec<real>{}.with_lowest(as<real>(0.05)).with_highest(as<real>(0.1)));
        const outside_lags found = reads_about(detector, 10, 20);
        std::printf("[ measured ] yin, lags 10 to 20: tones read from %.2f frames to %.2f\n", 10.0 + found.below,
                    20.0 + found.above);
        EXPECT_LT(found.below, -0.25);
        EXPECT_GT(found.below, -1.0);
        EXPECT_GT(found.above, 0.25);
        EXPECT_LT(found.above, 1.0);
    }


    // --- What a result rests on ------------------------------------------------------------------

    /// `frames` frames of `bad` at a level and a sign by a draw.
    template <typename S>
    std::vector<S> bad_frames(S bad, std::size_t frames, std::uint32_t seed) {
        std::vector<S> out(frames);
        std::uint32_t  word = catenae::xorshift32_start(seed, 0);
        for (S& sample : out) {
            const std::uint32_t draw = catenae::xorshift32_next(word);
            sample                   = bad * static_cast<S>(8 + draw % 8) / S{16} * (draw % 32 < 16 ? S{1} : S{-1});
        }
        return out;
    }

    /// After `before` frames of `bad`, a whole number of hops, a tone: each result that rests on the
    /// tone's frames alone is a fresh detector's that heard the tone alone, by its bits, and has a
    /// pitch. Returns how many results were compared.
    template <typename Detector>
    std::size_t forgets(typename Detector::input_port::value_type bad, std::size_t before) {
        using real                  = typename Detector::input_port::value_type;
        constexpr std::size_t hop   = Detector::hop_frames;
        constexpr std::size_t rests = rests_on<Detector>();
        const std::size_t     tail  = (rests / hop + 3) * hop;
        const auto     period       = static_cast<std::uint32_t>(11 * yin_support::longest_period<Detector>::value / 2);
        const Detector detector     = made<Detector>(yin_spec<real>{});
        const std::vector<real> tone = samples<real>(sum(wave(step_of(period, 10), tail), noise(3, tail, 8192)));
        rig<Detector>           fresh(detector);
        rig<Detector>           used(detector);
        std::vector<typename Detector::result_type> unused;
        used.run(bad_frames(bad, before, 9), 0, before, hop, unused);
        const auto  expect   = fresh.results(tone);
        const auto  got      = used.results(tone);
        std::size_t compared = 0;
        for (std::size_t i = 0; i < expect.size(); ++i) {
            if ((i + 1) * hop < rests) {
                continue;
            }
            ++compared;
            EXPECT_TRUE(same_bytes(got[i], expect[i]))
                << "the result " << (i + 1) * hop << " frames after the last bad one";
            EXPECT_GT(got[i][0].period, real{2});
        }
        return compared;
    }

    /// Loud frames, 1e38, whose squares overflow in float and are only loud in double, frames whose
    /// squares overflow in either, infinities and NaNs.
    template <typename S>
    std::array<S, 6> bad_values() {
        return {as<S>(3e4),
                as<S>(1e15),
                as<S>(1e38),
                std::numeric_limits<S>::max() / S{4},
                std::numeric_limits<S>::infinity(),
                std::numeric_limits<S>::quiet_NaN()};
    }

    // @relation(CTN-YIN-010, scope=function)
    TYPED_TEST(yin_promises, AResultRestsOnItsLastFramesAlone) {
        for (const TypeParam bad : bad_values<TypeParam>()) {
            EXPECT_EQ(forgets<small<TypeParam>>(bad, 2000), 3U);
            EXPECT_EQ((forgets<yin<TypeParam, 1, 7, 5, 15>>(bad, 500)), 3U);
        }
    }

#if !defined(CATENAE_TEST_EMULATED)
    // After 120,000 frames of 1e38, of infinity or of NaN, the usual detector's result 720 frames on
    // is a fresh detector's.
    // @relation(CTN-YIN-010, scope=function)
    TYPED_TEST(yin_promises, TheUsualDetectorForgets120000BadFrames) {
        for (const TypeParam bad : bad_values<TypeParam>()) {
            EXPECT_EQ(forgets<usual<TypeParam>>(bad, 120000), 3U);
        }
    }
#endif

    /// How long one bad sample is heard: the frames from it to the last frame of the last result it
    /// took and of the first that is right again, the furthest and the nearest over its places.
    struct heard {
        std::size_t last_taken   = 0;
        std::size_t first_right  = std::numeric_limits<std::size_t>::max();
        std::size_t latest_right = 0;
        std::size_t wrong        = 0;
    };

    /// A tone with a NaN in place of one frame, at each of `places` places from a hop's first frame
    /// on: a result whose last frames hold the NaN has no pitch, and every other is the bits of the
    /// tone's own.
    template <typename Detector>
    heard hears_one_bad_sample(std::size_t places) {
        using real                       = typename Detector::input_port::value_type;
        constexpr std::size_t   hop      = Detector::hop_frames;
        constexpr std::size_t   rests    = rests_on<Detector>();
        const std::size_t       first    = (rests / hop + 2) * hop;
        const std::size_t       frames   = first + (rests / hop + 4) * hop;
        const Detector          detector = made<Detector>(usual_spec<real>());
        const std::vector<real> tone = samples<real>(sum(wave(step_of(137, 10), frames, 3), noise(3, frames, 8192)));
        rig<Detector>           clean(detector);
        const auto              expect = clean.results(tone);
        heard                   found;
        for (std::size_t place = 0; place < places; ++place) {
            std::vector<real> x = tone;
            x[first + place]    = std::numeric_limits<real>::quiet_NaN();
            rig<Detector> held(detector);
            const auto    got   = held.results(x);
            bool          right = false;
            for (std::size_t i = 0; i < got.size(); ++i) {
                const std::size_t end =
                    (i + 1) * hop; // the frames a result rests on are those from end - rests to end - 1
                const bool holds = end > first + place && end <= first + place + rests;
                found.wrong += holds ? (is_none(got[i][0]) && !is_none(expect[i][0]) ? 0U : 1U)
                                     : (same_bytes(got[i], expect[i]) ? 0U : 1U);
                if (holds) {
                    found.last_taken = std::max(found.last_taken, end - 1 - (first + place));
                }
                else if (end > first + place && !right) {
                    right              = true;
                    found.first_right  = std::min(found.first_right, end - 1 - (first + place));
                    found.latest_right = std::max(found.latest_right, end - 1 - (first + place));
                }
            }
        }
        return found;
    }

    // The frames a result rests on are no more than the window and the lags before it, and no
    // fewer: a NaN at each place in a hop takes every result that holds it and none after.
    // @relation(CTN-YIN-010, CTN-YIN-008, scope=function)
    TYPED_TEST(yin_promises, OneBadSampleIsHeardForTheFramesAResultRestsOn) {
        const heard found = hears_one_bad_sample<small<TypeParam>>(8);
        EXPECT_EQ(found.wrong, 0U);
        EXPECT_EQ(found.last_taken, 96U);  // 48 + 40 + 9 frames, less the sample's own
        EXPECT_EQ(found.first_right, 97U); // by its place in a hop of 8
        EXPECT_EQ(found.latest_right, 104U);
    }

#if !defined(CATENAE_TEST_EMULATED)
    // @relation(CTN-YIN-010, CTN-YIN-008, scope=function)
    TEST(yin_memory, TheUsualDetectorHearsOneBadSampleFor668Frames) {
        const heard found = hears_one_bad_sample<usual<float>>(120);
        std::printf(
            "[ measured ] yin, one NaN at each place in a hop: the last result it takes ends %llu frames after it, "
            "the first right one %llu to %llu\n",
            static_cast<unsigned long long>(found.last_taken), static_cast<unsigned long long>(found.first_right),
            static_cast<unsigned long long>(found.latest_right));
        EXPECT_EQ(found.wrong, 0U);
        EXPECT_EQ(found.last_taken, 668U);
        EXPECT_EQ(found.first_right, 669U);
        EXPECT_EQ(found.latest_right, 788U);
    }
#endif


    // --- Any split -------------------------------------------------------------------------------

    /// The input in calls whose lengths are `lengths` in turn, over and over: after each call that
    /// completed a result the latest is the one calls of a hop gave at that count, by its bits, and
    /// at the end the whole state is the bytes of theirs.
    template <typename Detector>
    void splits_the_same(const Detector& detector, const std::vector<typename Detector::input_port::value_type>& in,
                         const std::vector<std::size_t>& lengths) {
        constexpr std::size_t channels = Detector::input_port::channels;
        const std::size_t     frames   = in.size() / channels;
        rig<Detector>         by_hop(detector);
        const auto            expect = by_hop.results(in);
        rig<Detector>         held(detector);
        std::size_t           wrong = 0;
        std::size_t           turn  = 0;
        for (std::size_t at = 0; at < frames; ++turn) {
            const std::size_t   call   = std::min(lengths[turn % lengths.size()], frames - at);
            const std::uint32_t before = held.ready();
            held.analyze(in.data() + at * channels, call);
            at += call;
            EXPECT_EQ(held.ready(), at / Detector::hop_frames);
            if (held.ready() != before && held.ready() <= expect.size()) {
                wrong += same_bytes(held.latest(), expect[held.ready() - 1]) ? 0U : 1U;
            }
        }
        EXPECT_EQ(wrong, 0U) << "results that are not those of calls of a hop, in calls of " << lengths[0] << " and on";
        EXPECT_TRUE(same_bytes(held.current(), by_hop.current())) << "in calls of " << lengths[0] << " and on";
    }

    /// Calls of a frame, of primes, of several hops and of none, for a detector whose hop is `hop`.
    std::vector<std::vector<std::size_t>> call_lengths(std::size_t hop) {
        return {{1},
                {2, 3, 5, 7, 11, 13, 17},
                {3, 0, 1, 4},
                {4, 4, 4, 1},
                {2 * hop + 3, 5 * hop, 3 * hop + 1},
                {hop - 1, hop + 1},
                {hop, 1, hop, hop, 2}};
    }

    // @relation(CTN-YIN-011, scope=function)
    TYPED_TEST(yin_promises, GivesTheSameBitsUnderAnySplit) {
        using real                 = TypeParam;
        const std::vector<real> in = samples<real>(then(rough(264, 8), then(level(0, 40), rough(264, 9))));
        for (const std::vector<std::size_t>& lengths : call_lengths(8)) {
            splits_the_same(made<small<real>>(yin_spec<real>{}), in, lengths);
        }
        for (const std::vector<std::size_t>& lengths : call_lengths(5)) {
            splits_the_same(made<yin<real, 1, 7, 5, 15>>(yin_spec<real>{}), in, lengths);
        }
        const std::vector<real> two =
            yin_support::interleaved<real>({samples<real>(rough(280, 10)), samples<real>(noise(11, 280))});
        for (const std::vector<std::size_t>& lengths : call_lengths(8)) {
            splits_the_same(made<yin<real, 2, 40, 8, 48>>(yin_spec<real>{}), two, lengths);
        }
    }

#if !defined(CATENAE_TEST_EMULATED)
    // @relation(CTN-YIN-011, scope=function)
    TYPED_TEST(yin_promises, TheUsualDetectorGivesTheSameBitsUnderAnySplit) {
        using real                 = TypeParam;
        const std::vector<real> in = samples<real>(then(rough(1500, 8), then(level(0, 300), rough(1200, 9))));
        for (const std::vector<std::size_t>& lengths : call_lengths(120)) {
            splits_the_same(made<usual<real>>(usual_spec<real>()), in, lengths);
        }
    }

    /// The chain a detector stands behind: what makes any input finite, a decimator by `Factor`, a
    /// low-pass of second order at 0.2 cycles per sample of the detector's rate, and the tap.
    template <std::size_t Factor>
    auto chain_by() {
        const auto low = catenae::butterworth_design<float, 2>::from_spec(catenae::butterworth_spec{}.with_cutoff(0.2));
        EXPECT_TRUE(low.has_value());
        return catenae::sanitize<float, 1>{} | catenae::iir_down_by<float, 1, Factor, catenae::economy>{}
               | catenae::butterworth<float, 1, 2>{*low} | catenae::tap{made<usual<float>>(usual_spec<float>())};
    }

    /// What the chain's detector held after an input, and each result a caller saw after a call.
    struct chain_run {
        std::vector<std::uint8_t>      state;
        std::vector<yin_result<float>> results; ///< by its count, the ones no call returned on left as zeros
        std::uint32_t                  ready = 0;
        std::uint32_t                  lost  = 0; ///< results gone before a call returned
    };

    /// The chain by `Factor` over `in` in calls of `call` frames of the host's.
    template <std::size_t Factor>
    chain_run run_chain(const std::vector<float>& in, std::size_t call) {
        using detector           = usual<float>;
        const auto         chain = chain_by<Factor>();
        const auto         held  = std::make_unique<catenae::memory_of<decltype(chain)>>();
        std::vector<float> out(chain.max_outputs_for(call));
        chain_run          found;
        chain.reset(held->state);
        const auto& tap   = catenae::stage<detector>(chain);
        const auto& state = chain.template stage_state<detector>(held->state);
        for (std::size_t at = 0; at < in.size(); at += call) {
            const std::size_t frames = std::min(call, in.size() - at);
            static_cast<void>(
                chain.process(*held, catenae::span<const float>(in.data() + at, frames), catenae::span<float>(out)));
            const std::uint32_t ready = tap.analyzer().results_ready(state);
            if (ready != found.ready) {
                found.lost += ready - found.ready - 1;
                found.results.resize(ready);
                found.results[ready - 1] = tap.analyzer().result(state)[0];
                found.ready              = ready;
            }
        }
        found.state.resize(sizeof(state));
        std::memcpy(found.state.data(), &state, sizeof(state));
        return found;
    }

    /// The chain by `Factor` over a tone under noise, in calls of a frame, of 48, of 441 and of the
    /// whole input: the detector's state at the end is the bytes of the one that calls of a hop
    /// left, and each result a call returned on is theirs.
    template <std::size_t Factor>
    void the_chain_splits_the_same() {
        const std::size_t        frames = 900 * Factor;
        const auto               period = static_cast<std::uint32_t>(773 * Factor);
        const std::vector<float> in = samples<float>(sum(wave(step_of(period, 10), frames, 4), noise(4, frames, 8192)));
        const chain_run          expect = run_chain<Factor>(in, 120 * Factor);
        EXPECT_GE(expect.ready, 7U);
        EXPECT_EQ(expect.lost, 0U);
        EXPECT_NEAR(static_cast<double>(expect.results.back().period), 77.3, 0.05);
        for (const std::size_t call : {std::size_t{1}, std::size_t{48}, std::size_t{441}, frames}) {
            const chain_run got = run_chain<Factor>(in, call);
            EXPECT_EQ(got.ready, expect.ready);
            EXPECT_TRUE(got.state == expect.state) << "by " << Factor << " in calls of " << call;
            for (std::size_t i = 0; i < got.results.size() && i < expect.results.size(); ++i) {
                const bool returned = got.results[i].period > 0.0F || got.results[i].aperiodicity > 0.0F;
                EXPECT_TRUE(!returned || same_bytes(got.results[i], expect.results[i])) << "result " << i;
            }
        }
    }

    // @relation(CTN-YIN-011, scope=function)
    TEST(yin_chain, GivesTheSameBitsUnderAnySplitAtEachFactor) {
        the_chain_splits_the_same<2>();
        the_chain_splits_the_same<3>();
        the_chain_splits_the_same<4>();
        the_chain_splits_the_same<8>();
        the_chain_splits_the_same<16>();
    }

    // A call that ends several hops leaves the last result alone to read: by 4 over four seconds at
    // 48 kHz, 25 of 400 results in calls of 512 frames, and none in calls of 480, one hop.
    // @relation(CTN-YIN-011, scope=function)
    TEST(yin_chain, ACallOfSeveralHopsLeavesTheLastResultAlone) {
        const std::vector<float> in   = samples<float>(wave(step_of(3092, 10), 192000, 2));
        const chain_run          wide = run_chain<4>(in, 512);
        const chain_run          hop  = run_chain<4>(in, 480);
        std::printf(
            "[ measured ] yin by 4, four seconds: %u results and %u gone before a call of 512 frames returned, %u "
            "in calls of 480\n",
            static_cast<unsigned>(wide.ready), static_cast<unsigned>(wide.lost), static_cast<unsigned>(hop.lost));
        EXPECT_EQ(wide.ready, 400U);
        EXPECT_EQ(wide.lost, 25U);
        EXPECT_EQ(hop.ready, 400U);
        EXPECT_EQ(hop.lost, 0U);
    }

    /// A second of a constant through the chain by `Factor` at 12 kHz of the detector's: whether
    /// the last result has no pitch at an aperiodicity of 1.
    template <std::size_t Factor>
    bool a_constant_has_no_pitch(float held) {
        const std::vector<float> in(12000 * Factor, held);
        const chain_run          got = run_chain<Factor>(in, 480 * Factor);
        return got.ready == 100U && is_none(got.results.back());
    }

    // Behind the chain a constant held for a second has no pitch, though the chain's recursive
    // filters end in a cycle of a few last bits: at each factor, twelve constants either way.
    // @relation(CTN-YIN-008, scope=function)
    TEST(yin_chain, AConstantHeldForASecondHasNoPitchAtEachFactor) {
        std::size_t pitched = 0;
        for (const float held : {1e-6F, 1e-4F, 0.003F, 0.01F, 0.05F, 0.1F, 0.2F, 0.3F, 0.5F, 0.7F, 0.9F, 1.0F}) {
            for (const float sign : {1.0F, -1.0F}) {
                pitched += a_constant_has_no_pitch<2>(held * sign) ? 0U : 1U;
                pitched += a_constant_has_no_pitch<3>(held * sign) ? 0U : 1U;
                pitched += a_constant_has_no_pitch<4>(held * sign) ? 0U : 1U;
                pitched += a_constant_has_no_pitch<8>(held * sign) ? 0U : 1U;
                pitched += a_constant_has_no_pitch<16>(held * sign) ? 0U : 1U;
            }
        }
        EXPECT_EQ(pitched, 0U);
    }
#endif


    // --- Channels --------------------------------------------------------------------------------

    /// A detector of three channels beside three of one channel, each given one of the channels:
    /// every result of each channel is its own detector's, by its bits.
    template <typename S, std::size_t Longest, std::size_t Hop, std::size_t Window>
    void channels_are_their_own(const std::vector<std::vector<S>>& channels, const yin_spec<S>& spec) {
        using three = yin<S, 3, Longest, Hop, Window>;
        using one   = yin<S, 1, Longest, Hop, Window>;
        rig<three> together(made<three>(spec));
        const auto got = together.results(yin_support::interleaved<S>(channels));
        ASSERT_GT(got.size(), 6U);
        std::size_t pitched = 0;
        for (std::size_t c = 0; c < 3; ++c) {
            rig<one>   alone(made<one>(spec));
            const auto expect = alone.results(channels[c]);
            ASSERT_EQ(expect.size(), got.size());
            for (std::size_t i = 0; i < got.size(); ++i) {
                EXPECT_TRUE(same_bytes(got[i][c], expect[i][0])) << "channel " << c << ", result " << i;
                pitched += got[i][c].period > S{0} ? 1U : 0U;
            }
        }
        EXPECT_GT(pitched, 6U);
    }

    /// Three channels that share nothing: a tone, a tone with a NaN in it and then silence, and
    /// another tone under noise.
    template <typename S>
    std::vector<std::vector<S>> three_channels(std::size_t frames, std::uint32_t period) {
        std::vector<S> broken =
            samples<S>(then(wave(step_of(period * 2 + 7, 10), frames / 2, 2), level(0, frames - frames / 2)));
        broken[frames / 4]        = std::numeric_limits<S>::quiet_NaN();
        const std::vector<S> low  = samples<S>(wave(step_of(period * 3 + 1, 10), frames, 3));
        const std::vector<S> high = samples<S>(sum(wave(step_of(period, 10), frames), noise(13, frames, 4096)));
        return {low, broken, high};
    }

    // @relation(CTN-YIN-012, scope=function)
    TYPED_TEST(yin_promises, EachChannelIsADetectorOfItsOwn) {
        channels_are_their_own<TypeParam, 40, 8, 48>(three_channels<TypeParam>(400, 61), yin_spec<TypeParam>{});
        channels_are_their_own<TypeParam, 7, 5, 15>(three_channels<TypeParam>(200, 17), yin_spec<TypeParam>{});
    }

    /// A detector of two channels beside two of one channel, each given one of the channels: every
    /// result of each channel is its own detector's, by its bits. Returns each channel's last result.
    template <typename S>
    std::array<yin_result<S>, 2> two_beside_one(const std::vector<S>& left, const std::vector<S>& right) {
        using two = yin<S, 2, 40, 8, 48>;
        rig<two>                            together(made<two>(yin_spec<S>{}));
        const std::array<std::vector<S>, 2> channels{left, right};
        const auto                          got = together.results(yin_support::interleaved<S>({left, right}));
        EXPECT_EQ(got.size(), 13U);
        for (std::size_t c = 0; c < 2; ++c) {
            rig<small<S>> alone(made<small<S>>(yin_spec<S>{}));
            const auto    expect = alone.results(channels[c]);
            EXPECT_EQ(expect.size(), got.size());
            for (std::size_t i = 0; i < got.size() && i < expect.size(); ++i) {
                EXPECT_TRUE(same_bytes(got[i][c], expect[i][0])) << "channel " << c << ", result " << i;
            }
        }
        return got.empty() ? std::array<yin_result<S>, 2>{} : got.back();
    }

    // Two channels on opposite sides of the floor, which is of a channel's own sum of squares: a
    // ripple a few last bits deep under a constant of 1/4, which is read, beside the same ripple
    // under 0.49, whose sums are under their floor, each way round; and a tone beside the ripple
    // that has no pitch. A floor taken from the other channel's squares gives the ripple under 0.49
    // a pitch, or takes the other's away.
    // @relation(CTN-YIN-012, scope=function)
    TYPED_TEST(yin_promises, AChannelsFloorIsOfItsOwnSquares) {
        using real                    = TypeParam;
        const std::vector<real> read  = rippled(as<real>(0.25), 104);
        const std::vector<real> under = rippled(as<real>(0.49), 104);
        const std::vector<real> tone  = samples<real>(wave(step_of(137, 10), 104, 2));
        for (const std::vector<real>& heard : {read, tone}) {
            const auto one_way = two_beside_one(heard, under);
            EXPECT_GT(one_way[0].period, real{5});
            EXPECT_TRUE(is_none(one_way[1]));
            const auto other_way = two_beside_one(under, heard);
            EXPECT_TRUE(is_none(other_way[0]));
            EXPECT_GT(other_way[1].period, real{5});
        }
    }

#if !defined(CATENAE_TEST_EMULATED)
    // @relation(CTN-YIN-012, scope=function)
    TYPED_TEST(yin_promises, EachChannelOfTheUsualDetectorIsADetectorOfItsOwn) {
        channels_are_their_own<TypeParam, 300, 120, 360>(three_channels<TypeParam>(2400, 413), usual_spec<TypeParam>());
    }
#endif


    // --- A design set between calls --------------------------------------------------------------

    /// A detector that runs `first` until `place` frames into its `hops`th hop and `second` from
    /// there: every result after is that of a detector which ran `second` from its reset, by its
    /// bits, and every one before is `first`'s. Returns how many of the results after differ from
    /// what `first` would have given.
    template <typename Detector>
    std::size_t takes_a_design_at(const Detector& first, const Detector& second, std::size_t hops, std::size_t place,
                                  const std::vector<typename Detector::input_port::value_type>& in) {
        constexpr std::size_t                       hop = Detector::hop_frames;
        rig<Detector>                               kept(first);
        rig<Detector>                               other(second);
        rig<Detector>                               held(first);
        const auto                                  before = kept.results(in);
        const auto                                  after  = other.results(in);
        std::vector<typename Detector::result_type> got;
        const std::size_t                           set_at = hops * hop + place;
        held.run(in, 0, hops * hop, hop, got);
        if (place > 0) {
            held.analyze(in.data() + hops * hop, place);
        }
        held.detector().set_design(second.design());
        if (place > 0) {
            held.run(in, set_at, hop - place, hop - place, got);
        }
        held.run(in, got.size() * hop, in.size() - got.size() * hop, hop, got);
        EXPECT_EQ(got.size(), after.size());
        std::size_t moved = 0;
        for (std::size_t i = 0; i < got.size() && i < after.size(); ++i) {
            const auto& expect = i < hops ? before[i] : after[i];
            EXPECT_TRUE(same_bytes(got[i], expect))
                << "result " << i << ", the design set " << place << " frames into hop " << hops;
            moved += i >= hops && !same_bytes(before[i], after[i]) ? 1U : 0U;
        }
        return moved;
    }

    // Two notes, the second an octave under the first, and two designs, the second searching longer
    // lags at another threshold than the first: set at each place in a hop, with the window part
    // full and full.
    // @relation(CTN-YIN-013, scope=function)
    TYPED_TEST(yin_promises, ADesignSetBetweenCallsIsWholeAtTheNextResult) {
        using real = TypeParam;
        const small<real> narrow =
            made<small<real>>(yin_spec<real>{}.with_lowest(as<real>(0.0625)).with_highest(as<real>(0.125)));
        const small<real>       wide = made<small<real>>(yin_spec<real>{}.with_threshold(as<real>(0.25)));
        const std::vector<real> in =
            samples<real>(then(wave(step_of(117, 10), 160, 2), wave(step_of(234, 10), 160, 2)));
        for (const std::size_t hops : {std::size_t{0}, std::size_t{3}, std::size_t{11}, std::size_t{22}}) {
            for (std::size_t place = 0; place < 8; ++place) {
                EXPECT_GT(takes_a_design_at(narrow, wide, hops, place, in), 4U);
                EXPECT_GT(takes_a_design_at(wide, narrow, hops, place, in), 4U);
            }
        }
    }

#if !defined(CATENAE_TEST_EMULATED)
    // @relation(CTN-YIN-013, scope=function)
    TYPED_TEST(yin_promises, ADesignSetInTheUsualDetectorIsWholeAtTheNextResult) {
        using real = TypeParam;
        const usual<real> narrow =
            made<usual<real>>(yin_spec<real>{}.with_lowest(as<real>(0.0125)).with_highest(as<real>(0.125)));
        const usual<real>       wide = made<usual<real>>(usual_spec<real>().with_threshold(as<real>(0.25)));
        const std::vector<real> in =
            samples<real>(then(wave(step_of(617, 10), 1200, 2), wave(step_of(1234, 10), 1200, 2)));
        for (const std::size_t place : {std::size_t{0}, std::size_t{1}, std::size_t{59}, std::size_t{119}}) {
            EXPECT_GT(takes_a_design_at(narrow, wide, 4, place, in), 4U);
            EXPECT_GT(takes_a_design_at(wide, narrow, 9, place, in), 4U);
        }
    }
#endif

    // Through a tap in a chain, found by the detector's type: the chain's results after are those of
    // a chain that had the design from its reset.
    // @relation(CTN-YIN-013, CAT-TAP-005, CAT-TAP-006, scope=function)
    TYPED_TEST(yin_promises, ADesignIsSetThroughATapInAChain) {
        using real     = TypeParam;
        using detector = small<real>;
        const detector narrow =
            made<detector>(yin_spec<real>{}.with_lowest(as<real>(0.0625)).with_highest(as<real>(0.125)));
        const detector          wide  = made<detector>(yin_spec<real>{}.with_threshold(as<real>(0.25)));
        auto                    chain = catenae::chain(catenae::tap{narrow});
        const auto              other = catenae::chain(catenae::tap{wide});
        const auto              held  = std::make_unique<catenae::memory_of<decltype(chain)>>();
        const auto              apart = std::make_unique<catenae::memory_of<decltype(other)>>();
        const std::vector<real> in =
            samples<real>(then(wave(step_of(117, 10), 160, 2), wave(step_of(234, 10), 160, 2)));
        std::vector<real> out(in.size());
        chain.reset(held->state);
        other.reset(apart->state);
        const auto& mine   = chain.template stage_state<detector>(held->state);
        const auto& theirs = other.template stage_state<detector>(apart->state);
        std::size_t moved  = 0;
        for (std::size_t at = 0; at < in.size(); at += 4) {
            if (at == 100) {
                // The narrow design reads the second note an octave high or not at all; the wide one reads it.
                catenae::apply_design<detector>(chain, wide.design());
                EXPECT_TRUE(same_bytes(catenae::stage<detector>(chain).analyzer().design(), wide.design()));
            }
            static_cast<void>(
                chain.process(*held, catenae::span<const real>(in.data() + at, 4), catenae::span<real>(out.data(), 4)));
            static_cast<void>(other.process(*apart, catenae::span<const real>(in.data() + at, 4),
                                            catenae::span<real>(out.data(), 4)));
            const auto& got    = catenae::stage<detector>(chain).analyzer().result(mine);
            const auto& expect = catenae::stage<detector>(other).analyzer().result(theirs);
            if (at >= 100) {
                EXPECT_TRUE(at < 104 || same_bytes(got, expect)) << at << " frames in";
            }
            else {
                moved += same_bytes(got, expect) ? 0U : 1U;
            }
        }
        EXPECT_GT(moved, 4U) << "the two designs gave the same results, so the test shows nothing";
    }


    // --- At rest ---------------------------------------------------------------------------------

    /// At rest, and for every frame short of a hop, no result is ready and each channel's period and
    /// aperiodicity read 0; the hop's last frame completes the first.
    template <typename Detector>
    void rests(const typename Detector::spec_type& spec) {
        using real                       = typename Detector::input_port::value_type;
        constexpr std::size_t   channels = Detector::input_port::channels;
        rig<Detector>           held(made<Detector>(spec));
        const std::vector<real> in(Detector::hop_frames * channels, as<real>(0.25));
        for (int again = 0; again < 2; ++again) {
            for (std::size_t n = 0; n < Detector::hop_frames; ++n) {
                EXPECT_EQ(held.ready(), 0U);
                for (const yin_result<real>& channel : held.latest()) {
                    EXPECT_EQ(bits_of(channel.period), bits_of(real{0}));
                    EXPECT_EQ(bits_of(channel.aperiodicity), bits_of(real{0}));
                }
                held.analyze(in.data() + n * channels, 1);
            }
            EXPECT_EQ(held.ready(), 1U);
            // A constant: no pitch, at an aperiodicity of 1, which is not rest's 0.
            EXPECT_TRUE(is_none(held.latest()[channels - 1]));
            held.rest();
        }
    }

    // @relation(CTN-YIN-014, scope=function)
    TYPED_TEST(yin_promises, ReadsZeroAtRest) {
        rests<small<TypeParam>>(yin_spec<TypeParam>{});
        rests<yin<TypeParam, 2, 7, 5, 15>>(yin_spec<TypeParam>{});
        rests<tiny<TypeParam>>(yin_spec<TypeParam>{});
        rests<yin<TypeParam, 2, 300, 120, 360>>(usual_spec<TypeParam>());
    }


    // --- The rows --------------------------------------------------------------------------------

    /// Equation 22's weight for the lag `lag` lags past the whole lag a read stands `phase` past:
    /// a sinc under a raised cosine that ends 8 lags past the nearest whole lag on that side.
    long double weight_of(int lag, long double phase) {
        const long double pi   = 3.141592653589793238462643383279502884L;
        const long double from = static_cast<long double>(lag) - phase;
        const long double u    = from < 0.0L ? -from : from;
        const long double near = from <= 0.0L ? phase : 1.0L - phase; // to the nearest whole lag on that side
        if (u < 1e-12L) {
            return 1.0L;
        }
        return std::sin(pi * u) / (pi * u) * (0.5L + 0.5L * std::cos(pi * u / (near + 8.0L)));
    }

    // The rows written again from the formula, in long double by the maths library: 32 rows of 16,
    // each within 1e-14 of its weights over their sum, the sum within 1.63e-4 of 1; float's rows are
    // double's, each rounded once. The rows are the kernel's constants, reached there since nothing
    // public names them.
    // @relation(CTN-YIN-016, scope=function)
    TEST(yin_rows, AreEquation22sOverTheirSums) {
        const auto& rows       = catinuum::detail::k_yin_rows<double>;
        const auto& short_rows = catinuum::detail::k_yin_rows<float>;
        static_assert(std::tuple_size<std::decay_t<decltype(rows)>>::value == 32, "32 rows");
        static_assert(std::tuple_size<std::decay_t<decltype(rows[0])>>::value == 16, "of 16 weights");
        static constexpr auto again    = catinuum::detail::make_yin_rows<double>(); // a constant expression
        long double           furthest = 0.0L;
        long double           off      = 0.0L;
        std::size_t           unlike   = 0;
        for (std::size_t p = 0; p < 32; ++p) {
            const long double           phase = static_cast<long double>(p) / 32.0L;
            std::array<long double, 16> weights{};
            long double                 total = 0.0L;
            for (std::size_t n = 0; n < 16; ++n) {
                weights[n] = weight_of(static_cast<int>(n) - 7, phase);
                total += weights[n];
            }
            furthest = std::max(furthest, std::fabs(total - 1.0L));
            for (std::size_t n = 0; n < 16; ++n) {
                off = std::max(off, std::fabs(static_cast<long double>(rows[p][n]) - weights[n] / total));
                unlike += bits_of(short_rows[p][n]) != bits_of(static_cast<float>(rows[p][n])) ? 1U : 0U;
                unlike += bits_of(again[p][n]) != bits_of(rows[p][n]) ? 1U : 0U;
            }
        }
        std::printf(
            "[ measured ] yin's rows: a row's sum within %.5Le of 1 before it is divided; a weight within %.1Le of "
            "the formula's\n",
            furthest, off);
        EXPECT_LE(furthest, 1.63e-4L);
        EXPECT_GT(furthest, 1.5e-4L);
        EXPECT_LT(off, 1e-14L);
        EXPECT_EQ(unlike, 0U);
        // A read on a whole lag is that lag's value: a 1 among zeros.
        for (std::size_t n = 0; n < 16; ++n) {
            EXPECT_TRUE(same(rows[0][n], n == 7 ? 1.0 : 0.0)) << n;
        }
    }


    // --- Pins ------------------------------------------------------------------------------------

    /// Prints a pin as its row of tests/support/yin_fingerprints.h, and holds it to the row there.
    void holds_its_pin(const char* name, std::uint64_t f32, std::uint64_t f64) {
        std::printf("[ pin yin ] {\"%s\", 0x%016llxull, 0x%016llxull},\n", name, static_cast<unsigned long long>(f32),
                    static_cast<unsigned long long>(f64));
        for (const yin_fingerprints::row& row : yin_fingerprints::rows) {
            if (std::strcmp(row.name, name) == 0) {
                EXPECT_EQ(f32, row.f32) << name << " in float";
                EXPECT_EQ(f64, row.f64) << name << " in double";
                return;
            }
        }
        ADD_FAILURE() << "no pin named " << name;
    }

    /// The fingerprint of every result of a detector over a signal from rest, in calls of a hop. The
    /// samples are the counts alone where `seed` is 0, and have last bits of their own by `seed`
    /// elsewhere.
    template <typename Detector>
    std::uint64_t fingerprint_of(const typename Detector::spec_type& spec, const std::vector<counts>& channels,
                                 std::uint32_t seed) {
        using real = typename Detector::input_port::value_type;
        std::vector<std::vector<real>> each;
        for (const counts& channel : channels) {
            each.push_back(seed == 0 ? samples<real>(channel) : fine<real>(channel, seed));
        }
        rig<Detector>            held(made<Detector>(spec));
        yin_support::fingerprint print;
        for (const auto& result : held.results(yin_support::interleaved<real>(each))) {
            print.add(result);
        }
        return print.value();
    }

    /// The fingerprint of a format's rows, by their bits, row by row.
    template <typename S>
    std::uint64_t fingerprint_of_rows() {
        yin_support::fingerprint print;
        for (const auto& row : catinuum::detail::k_yin_rows<S>) {
            for (const S weight : row) {
                print.add(bits_of(weight));
            }
        }
        return print.value();
    }

    // @relation(CTN-YIN-016, scope=function)
    TEST(yin_pins, TheRows) {
        holds_its_pin("rows", fingerprint_of_rows<float>(), fingerprint_of_rows<double>());
    }

    /// A pin of one signal through a detector's type in float and in double.
    template <std::size_t Ch, std::size_t Longest, std::size_t Hop, std::size_t Window>
    void pins(const char* name, double highest, const std::vector<counts>& channels, std::uint32_t seed = 0) {
        using single = yin<float, Ch, Longest, Hop, Window>;
        using twice  = yin<double, Ch, Longest, Hop, Window>;
        holds_its_pin(
            name, fingerprint_of<single>(yin_spec<float>{}.with_highest(static_cast<float>(highest)), channels, seed),
            fingerprint_of<twice>(yin_spec<double>{}.with_highest(highest), channels, seed));
    }

    // Signals of whole counts through the usual detector and small ones, every result from rest; and
    // the same with last bits of their own, where a sum rounds in double too.
    // @relation(CTN-YIN-017, scope=function)
    TEST(yin_pins, TheResultsOfTheBatterysSignals) {
        pins<1, 300, 120, 360>("usual: a saw of 77.3 frames", 0.175, {wave(step_of(773, 10), 960, 4)});
        pins<1, 300, 120, 360>("usual: a tone of 41.3 frames, last bits", 0.175, {wave(step_of(413, 10), 720, 2)}, 1);
        pins<1, 40, 8, 48>("small: two notes and silence", 0.175,
                           {then(then(wave(step_of(91, 10), 200, 3), wave(step_of(137, 10), 200, 3)), level(0, 160))});
        pins<1, 40, 8, 48>("small: a tone under noise", 0.0,
                           {sum(wave(step_of(177, 10), 480, 2), noise(11, 480, 2048))});
        pins<1, 40, 8, 48>("small: a tone under noise, last bits", 0.0,
                           {sum(wave(step_of(177, 10), 480, 2), noise(11, 480, 2048))}, 2);
        pins<1, 40, 8, 48>("small: noise", 0.0, {noise(7, 480)});
        pins<1, 40, 8, 48>("small: a tone of 5.3 frames", 0.0, {wave(step_of(53, 10), 320)});
        pins<2, 40, 8, 48>(
            "small: two channels", 0.175,
            {wave(step_of(2345, 100), 320, 4), sum(wave(step_of(1149, 100), 320, 4), noise(3, 320, 1024))});
        pins<2, 40, 8, 48>(
            "small: two channels, last bits", 0.175,
            {wave(step_of(2345, 100), 320, 4), sum(wave(step_of(1149, 100), 320, 4), noise(3, 320, 1024))}, 3);
        pins<1, 7, 5, 15>("a longest period of 7 frames", 0.0, {wave(step_of(49, 10), 100, 2)});
        pins<1, 7, 5, 15>("a longest period of 7 frames, last bits", 0.0, {wave(step_of(49, 10), 100, 2)}, 4);
    }

#if !defined(CATENAE_TEST_EMULATED)
    // @relation(CTN-YIN-017, scope=function)
    TEST(yin_pins, TheUsualDetectorsResults) {
        pins<1, 300, 120, 360>("usual: a saw of 201.7 frames under noise", 0.175,
                               {sum(wave(step_of(2017, 10), 2400, 4), noise(5, 2400, 4096))});
        pins<1, 300, 120, 360>("usual: a saw of 201.7 frames under noise, last bits", 0.175,
                               {sum(wave(step_of(2017, 10), 2400, 4), noise(5, 2400, 4096))}, 5);
        pins<1, 300, 120, 360>("usual: three notes and silence", 0.175,
                               {then(then(wave(step_of(2903, 10), 720, 2), wave(step_of(617, 10), 720, 3)),
                                     then(wave(step_of(73, 10), 480, 3), level(0, 480)))});
        pins<1, 300, 120, 360>("usual: noise", 0.175, {noise(21, 1200)});
        pins<2, 300, 120, 360>(
            "usual: two channels", 0.175,
            {wave(step_of(1234, 10), 1200, 2), sum(wave(step_of(413, 10), 1200, 3), noise(8, 1200, 2048))});
        pins<2, 300, 120, 360>(
            "usual: two channels, last bits", 0.175,
            {wave(step_of(1234, 10), 1200, 2), sum(wave(step_of(413, 10), 1200, 3), noise(8, 1200, 2048))}, 6);
    }
#endif

} // namespace
