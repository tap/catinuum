/// @file test_yin_limits.cpp
/// @brief The pitch detector's limits of signals (include/catinuum/yin.h's card): noise under a tone,
/// noise of a narrow band, a strong second partial, a weak first one, stretched partials, a chain with
/// no low-pass, a sample that is not finite with no `sanitize`, and samples near the largest a float
/// has.
//
// Copyright 2026 Timothy Place
//
// Every signal is synthetic and is made here from integers, sums and products alone, with no function
// of the maths library but the square root, which every target rounds correctly, and the floor, which
// is exact, so each has the same bits on every target; the pink noise is catenae's own generator's. A
// line that opens "[ measured ]" is what this run counted: requirements/yin.sdoc gives each limit's
// figure over more signals, and a count here is held to a range about this run's own. What takes many
// partials or many seconds of signal runs on the hosted legs alone, and what it alone calls is compiled
// there alone.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae/iir_cascade.h"
#include "catenae/pink_noise.h"
#include "catenae/sanitize.h"
#include "catenae/span.h"
#include "catenae/tap.h"
#include "catenae/xorshift.h"
#include "catinuum/yin.h"

namespace {

    using catenae::span;

    using usual  = catinuum::yin<float, 1, 300, 120, 360>; ///< the detector every limit is stated of
    using result = catinuum::yin_result<float>;

#if defined(CATENAE_TEST_EMULATED)
    constexpr bool k_emulated = true;
#else
    constexpr bool k_emulated = false;
#endif

    /// A count for the hosted legs, and the one a board has time for.
    constexpr std::size_t sized(std::size_t hosted, std::size_t emulated) noexcept {
        return k_emulated ? emulated : hosted;
    }

    constexpr std::size_t k_hop  = usual::hop_frames;    ///< the detector's frames a result
    constexpr std::size_t k_most = k_hop * sized(16, 4); ///< the most of the host's frames a result

    constexpr double k_two_pi = 6.283185307179586476925;
    constexpr double k_ln10   = 2.302585092994045684018;

    /// A count as `%u` prints it.
    constexpr unsigned shown(std::size_t count) noexcept {
        return static_cast<unsigned>(count);
    }


    // --- Arithmetic with no maths library --------------------------------------------------------

    /// The cosine and the sine of an angle.
    struct angle {
        double cosine;
        double sine;
    };

    /// The angle of `turns` whole turns: its cosine and sine by their series about the nearest quarter
    /// turn, ten terms each, which leave under 1e-17 of 1. `std::floor` is exact.
    angle angle_of(double turns) noexcept {
        const double part    = turns - std::floor(turns);
        const int    quarter = static_cast<int>(part * 4.0 + 0.5);
        const double t       = k_two_pi * (part - 0.25 * static_cast<double>(quarter));
        double       cosine  = 1.0;
        double       sine    = t;
        double       even    = 1.0;
        double       odd     = t;
        for (int n = 1; n < 10; ++n) {
            const double m = 2.0 * static_cast<double>(n);
            even *= -t * t / ((m - 1.0) * m);
            odd *= -t * t / (m * (m + 1.0));
            cosine += even;
            sine += odd;
        }
        switch (quarter % 4) {
        case 0:
            return {cosine, sine};
        case 1:
            return {-sine, cosine};
        case 2:
            return {-cosine, -sine};
        default:
            return {sine, -cosine};
        }
    }

    /// e to the `x`, for an `x` within 8 of 0: the series at `x` / 64, squared six times. It is within
    /// 1e-13 of the value, relative.
    constexpr double exp_of(double x) noexcept {
        const double t    = x / 64.0;
        double       term = 1.0;
        double       sum  = 1.0;
        for (int n = 1; n < 14; ++n) {
            term *= t / static_cast<double>(n);
            sum += term;
        }
        for (int i = 0; i < 6; ++i) {
            sum *= sum;
        }
        return sum;
    }

    /// The amplitude `db` decibels over 1.
    double amplitude_of(double db) noexcept {
        return exp_of(db * k_ln10 / 20.0);
    }

    /// Draws from catenae's xorshift, a sequence a seed.
    class draws {
      public:
        explicit draws(std::uint32_t seed) noexcept
        : m_word(catenae::xorshift32_start(seed, 1)) {
            for (int i = 0; i < 8; ++i) {
                static_cast<void>(catenae::xorshift32_next(m_word));
            }
        }

        /// Uniform on [0, 1): a multiple of 2^-24.
        double uniform() noexcept {
            return static_cast<double>(catenae::xorshift32_next(m_word) >> 8U) * catenae::xorshift_unit;
        }

#if !defined(CATENAE_TEST_EMULATED)
        /// Close to normal, of mean 0 and variance 1: twelve draws uniform inside (-1, 1), summed and
        /// halved, exact in a double.
        double normal() noexcept {
            std::int64_t sum = 0;
            for (int i = 0; i < 12; ++i) {
                sum += catenae::xorshift32_centred(m_word);
            }
            return static_cast<double>(sum) * (catenae::xorshift_unit / 2.0);
        }
#endif

      private:
        std::uint32_t m_word;
    };

    /// Sines summed, each turning at a rate of its own: a sine is a point that a fixed rotation moves
    /// once a frame, so a frame costs four products a sine and no call.
    class partials {
      public:
        /// One more sine: `turns` cycles a frame, of `amplitude`, `phase` turns on at its first frame.
        void add(double turns, double amplitude, double phase) {
            const angle step = angle_of(turns);
            const angle at   = angle_of(phase);
            m_cosine.push_back(step.cosine);
            m_sine.push_back(step.sine);
            m_across.push_back(amplitude * at.cosine);
            m_up.push_back(amplitude * at.sine);
            m_power += amplitude * amplitude / 2.0;
        }

#if !defined(CATENAE_TEST_EMULATED)
        /// The sines' powers summed: the mean square of the sound over a long time.
        double power() const noexcept {
            return m_power;
        }
#endif

        /// The next frames of the sum.
        void fill(span<double> out) noexcept {
            const std::size_t count = m_up.size();
            for (double& frame : out) {
                double sum = 0.0;
                for (std::size_t i = 0; i < count; ++i) {
                    sum += m_up[i];
                    const double across = m_across[i] * m_cosine[i] - m_up[i] * m_sine[i];
                    m_up[i]             = m_across[i] * m_sine[i] + m_up[i] * m_cosine[i];
                    m_across[i]         = across;
                }
                frame = sum;
            }
        }

      private:
        std::vector<double> m_cosine;
        std::vector<double> m_sine;
        std::vector<double> m_across;
        std::vector<double> m_up;
        double              m_power = 0.0;
    };

    /// The sounds: a saw's partials fall as 1 / h, a pulse's do not fall, and a weak saw is a saw whose
    /// first partial is 40 dB under where a saw has it.
    enum class wave { saw, pulse, weak };

    /// Partial `h`'s level in a sound whose first is 1, or 0.01 in the weak saw.
    double level_of(wave kind, std::size_t h) noexcept {
        switch (kind) {
        case wave::saw:
            return 1.0 / static_cast<double>(h);
        case wave::pulse:
            return 1.0;
        case wave::weak:
            return h == 1 ? 0.01 : 1.0 / static_cast<double>(h);
        }
        return 0.0;
    }

    /// A steady sound at `hertz` at a host's rate: the wave's partials up to the lower of 20 kHz and 0.45
    /// of the rate, 0.1 for a level of 1, each at a phase drawn from `phases`. So it has the wave's
    /// spectrum and not its shape.
    partials sound_of(wave kind, double hertz, double rate, draws& phases) {
        const double      top   = std::min(20000.0, 0.45 * rate);
        const std::size_t count = std::max<std::size_t>(1, static_cast<std::size_t>(top / hertz));
        partials          sound;
        for (std::size_t h = 1; h <= count; ++h) {
            sound.add(static_cast<double>(h) * hertz / rate, 0.1 * level_of(kind, h), phases.uniform());
        }
        return sound;
    }

    /// How far above the pitch of the period `truth` a period reads, in cents: over 0 for sharp. The
    /// logarithm is the maths library's, and no signal is made from it.
    double cents_above(double period, double truth) noexcept {
        return 1200.0 * std::log2(truth / period);
    }

    /// Whether a result has a pitch within `cents` of the pitch whose period is `truth`.
    bool reads(const result& got, double truth, double cents) noexcept {
        return got.period > 0.0F && std::fabs(cents_above(static_cast<double>(got.period), truth)) <= cents;
    }


    // --- The chain -------------------------------------------------------------------------------

    /// The usual detector at a highest pitch of 0.175 cycles per sample and a threshold of 0.1.
    usual detector() noexcept {
        return usual::from_spec(catinuum::yin_spec<float>{}.with_highest(0.175F)).value();
    }

    /// The chain's low-pass: second order at 0.2 cycles per sample of the detector's rate.
    catenae::butterworth<float, 1, 2> low_pass() noexcept {
        return catenae::butterworth<float, 1, 2>{
            catenae::butterworth_design<float, 2>::from_spec(catenae::butterworth_spec{}.with_cutoff(0.2)).value()};
    }

    /// A chain that ends in the usual detector's tap, with its memory. A call gives it one hop of the
    /// detector's frames, `Factor` times as many of the host's, so every result is seen.
    template <std::size_t Factor, typename Chain>
    class listener {
      public:
        static constexpr std::size_t call_frames = k_hop * Factor; ///< the host's frames a call

        explicit listener(const Chain& chain)
        : m_chain(chain)
        , m_memory(std::make_unique<catenae::memory_of<Chain>>())
        , m_heard(Chain::max_outputs_for(call_frames)) {
            m_chain.reset(m_memory->state);
        }

        /// The chain at rest again.
        void reset() noexcept {
            m_chain.reset(m_memory->state);
            m_results = 0;
        }

        /// One call, of `call_frames` frames, and the result it completes.
        result hear(span<const float> in) {
            EXPECT_EQ(in.size(), call_frames);
            m_written       = m_chain.process(m_memory->state, m_memory->workspace, in, span<float>(m_heard));
            const auto& tap = catenae::stage<usual>(m_chain);
            const auto& st  = Chain::template stage_state<usual>(m_memory->state);
            ++m_results;
            EXPECT_EQ(tap.results_ready(st), m_results);
            return tap.result(st)[0];
        }

        /// Whether every frame the last call gave the detector was finite.
        bool heard_finite() const noexcept {
            return std::all_of(m_heard.begin(), m_heard.begin() + static_cast<std::ptrdiff_t>(m_written),
                               [](float v) { return std::isfinite(v); });
        }

      private:
        Chain                                      m_chain;
        std::unique_ptr<catenae::memory_of<Chain>> m_memory;
        std::vector<float>                         m_heard;
        std::size_t                                m_written = 0;
        std::uint32_t                              m_results = 0;
    };

    template <std::size_t Factor, typename Chain>
    listener<Factor, Chain> listen(const Chain& chain) {
        return listener<Factor, Chain>(chain);
    }

    /// The chain: `sanitize`, the decimator by `Factor`, the low-pass and the tap of a detector, the
    /// usual one unless another is given.
    template <std::size_t Factor>
    auto whole_chain(const usual& heard = detector()) {
        return listen<Factor>(catenae::sanitize<float, 1>{} | catenae::iir_down_by<float, 1, Factor>{} | low_pass()
                              | catenae::tap{heard});
    }

    /// The chain by 4 with no `sanitize`.
    auto chain_with_no_sanitize() {
        return listen<4>(catenae::iir_down_by<float, 1, 4>{} | low_pass() | catenae::tap{detector()});
    }

    /// The frames a test makes and gives: a call's at the highest rate.
    struct frames {
        std::array<double, k_most> sound;
        std::array<double, k_most> noise;
        std::array<float, k_most>  given;
    };

    /// The next `count` frames of `sound`, as the floats a chain is given.
    span<const float> next_call(partials& sound, frames& held, std::size_t count) noexcept {
        sound.fill(span<double>(held.sound.data(), count));
        std::transform(held.sound.begin(), held.sound.begin() + static_cast<std::ptrdiff_t>(count), held.given.begin(),
                       [](double v) { return static_cast<float>(v); });
        return span<const float>(held.given.data(), count);
    }


    // --- A strong second partial -----------------------------------------------------------------

    constexpr std::size_t k_draws = 8; ///< the phases each sound of three partials is tried at

    using phases = std::array<double, 3>;

    /// The last of `hops` results of the chain over three partials of `hertz` at 48 kHz, the second at
    /// 0.1 and the first and third `under` dB below it, each at its phase.
    result three_partials(double hertz, double under, const phases& at, std::size_t hops) {
        const double weak = 0.1 * amplitude_of(-under);
        partials     sound;
        sound.add(hertz / 48000.0, weak, at[0]);
        sound.add(2.0 * hertz / 48000.0, 0.1, at[1]);
        sound.add(3.0 * hertz / 48000.0, weak, at[2]);
        auto       chain = whole_chain<4>();
        const auto held  = std::make_unique<frames>();
        result     last{};
        for (std::size_t hop = 0; hop < hops; ++hop) {
            last = chain.hear(next_call(sound, *held, chain.call_frames));
        }
        return last;
    }

    /// Of the first `tried` phases, those at which the sound is read as itself and an octave high.
    struct octaves {
        std::size_t itself = 0;
        std::size_t high   = 0;
    };

    octaves octaves_read(double hertz, double under, const std::array<phases, k_draws>& at, std::size_t tried) {
        const std::size_t hops = sized(20, 10);
        octaves           read;
        for (std::size_t i = 0; i < tried; ++i) {
            const result got = three_partials(hertz, under, at[i], hops);
            read.itself += reads(got, 12000.0 / hertz, 50.0) ? 1U : 0U;
            read.high += reads(got, 6000.0 / hertz, 50.0) ? 1U : 0U;
        }
        return read;
    }

    std::array<phases, k_draws> drawn_phases() noexcept {
        draws                       drawn(0x32A7C5E1U);
        std::array<phases, k_draws> at{};
        for (phases& one : at) {
            for (double& phase : one) {
                phase = drawn.uniform();
            }
        }
        return at;
    }

    // Three partials, the second the strongest. With the first and third 12 dB under it the sound is
    // read as itself at every phase, and with them 20 dB under it an octave high at every phase: the
    // dip at the second partial's period is then under the threshold, and it is the first.
    // @relation(CTN-YIN-031, scope=function)
    TEST(yin_limits, AStrongSecondPartialReadsAnOctaveHigh) {
        const auto                  at    = drawn_phases();
        const std::size_t           tried = sized(k_draws, 2);
        const std::array<double, 4> pitches{440.0, 110.0, 220.0, 880.0};
        for (std::size_t i = 0; i < sized(4, 1); ++i) {
            const double  hertz = pitches[i];
            const octaves near  = octaves_read(hertz, 12.0, at, tried);
            const octaves far   = octaves_read(hertz, 20.0, at, tried);
            std::printf(
                "[ measured ] a second partial over the first and third, %.0f Hz, %u phases: 12 dB over, %u read "
                "as itself and %u an octave high; 20 dB over, %u and %u\n",
                hertz, shown(tried), shown(near.itself), shown(near.high), shown(far.itself), shown(far.high));
            EXPECT_EQ(near.itself, tried) << hertz;
            EXPECT_EQ(near.high, 0U) << hertz;
            EXPECT_EQ(far.high, tried) << hertz;
            EXPECT_EQ(far.itself, 0U) << hertz;
        }
    }

#if !defined(CATENAE_TEST_EMULATED)

    /// The least of 10, 10.5 and so on dB at which any of the phases reads the sound an octave high.
    double least_read_high(double hertz, const std::array<phases, k_draws>& at) {
        for (int half = 20; half < 60; ++half) {
            const double under = 0.5 * static_cast<double>(half);
            if (octaves_read(hertz, under, at, k_draws).high > 0) {
                return under;
            }
        }
        return 30.0;
    }

    // Where the octave begins, by half a decibel: the least level of the second partial over the other
    // two at which any of eight phases reads an octave high.
    // @relation(CTN-YIN-031, scope=function)
    TEST(yin_limits, WhereAStrongSecondPartialBeginsToReadHigh) {
        const auto at = drawn_phases();
        for (const double hertz : {110.0, 220.0, 440.0, 880.0}) {
            const double least = least_read_high(hertz, at);
            std::printf(
                "[ measured ] a second partial over the first and third, %.0f Hz: read an octave high from %.1f "
                "dB over them\n",
                hertz, least);
            EXPECT_GE(least, 14.5) << hertz;
            EXPECT_LE(least, 17.0) << hertz;
        }
    }

#endif // CATENAE_TEST_EMULATED


    // --- Stretched partials ----------------------------------------------------------------------

    /// The last of 20 results over a sound at 48 kHz whose partial h is at h times `hertz` times
    /// sqrt(1 + B h^2), at 0.1 / h, up to 20 kHz, each at a phase drawn: the same phases whatever B is.
    result stretched(double hertz, double b) {
        draws    drawn(0x34F2A3C9U);
        partials sound;
        for (std::size_t h = 1; h < static_cast<std::size_t>(20000.0 / hertz); ++h) {
            const double n     = static_cast<double>(h);
            const double at    = n * hertz * std::sqrt(1.0 + b * n * n);
            const double phase = drawn.uniform();
            if (at < 20000.0) {
                sound.add(at / 48000.0, 0.1 / n, phase);
            }
        }
        auto       chain = whole_chain<4>();
        const auto held  = std::make_unique<frames>();
        result     last{};
        for (std::size_t hop = 0; hop < 20; ++hop) {
            last = chain.hear(next_call(sound, *held, chain.call_frames));
        }
        return last;
    }

    // Partials stretched as a stiff string's are, at 110 Hz. The sound reads sharp of its first partial,
    // by more as B grows, and its aperiodicity stays under the threshold, so nothing marks it. With no
    // stretch it reads its first partial.
    // @relation(CTN-YIN-033, scope=function)
    TEST(yin_limits, StretchedPartialsReadSharp) {
        const std::array<double, 4> b{0.0, 1e-4, 4e-4, 1e-3};
        std::array<double, 4>       sharp{};
        std::array<double, 4>       deep{};
        for (std::size_t i = 0; i < b.size(); ++i) {
            const result got = stretched(110.0, b[i]);
            ASSERT_GT(got.period, 0.0F) << b[i];
            sharp[i] = cents_above(static_cast<double>(got.period), 12000.0 / (110.0 * std::sqrt(1.0 + b[i])));
            std::printf(
                "[ measured ] partials stretched by a B of %g at 110 Hz: read %.1f cents above the first, at an "
                "aperiodicity of %.3f\n",
                b[i], sharp[i], static_cast<double>(got.aperiodicity));
            deep[i] = static_cast<double>(got.aperiodicity);
            EXPECT_LT(got.aperiodicity, 0.1F) << b[i];
        }
        EXPECT_LT(std::fabs(sharp[0]), 1.0);
        EXPECT_LT(deep[0], 0.005);
        const std::array<double, 4> least{0.0, 7.0, 14.0, 21.0};
        const std::array<double, 4> most{0.0, 13.0, 22.0, 31.0};
        for (std::size_t i = 1; i < b.size(); ++i) {
            EXPECT_GE(sharp[i], least[i]) << b[i];
            EXPECT_LE(sharp[i], most[i]) << b[i];
            EXPECT_GT(deep[i], deep[i - 1]) << b[i];
        }
        EXPECT_GE(deep[1], 0.005);
        EXPECT_LE(deep[3], 0.08);
    }


    // --- Samples that are not sound --------------------------------------------------------------

    constexpr std::size_t k_period = 320; ///< a saw at 150 Hz comes again every 320 frames of 48 kHz

    /// A saw at 150 Hz at 48 kHz, which the usual detector reads at 80 frames: one period of it, given
    /// round and round.
    class steady_saw {
      public:
        /// The next `count` frames, in `held.given`.
        span<float> next(frames& held, std::size_t count) noexcept {
            const std::array<float, k_period>& period = one_period();
            for (std::size_t i = 0; i < count; ++i) {
                held.given[i] = period[m_at];
                m_at          = m_at + 1 == k_period ? 0 : m_at + 1;
            }
            return span<float>(held.given.data(), count);
        }

      private:
        /// The saw's period, made once.
        static const std::array<float, k_period>& one_period() {
            static const std::array<float, k_period> period = [] {
                draws                        drawn(0x40D1E2F3U);
                partials                     sound = sound_of(wave::saw, 150.0, 48000.0, drawn);
                std::array<double, k_period> exact{};
                std::array<float, k_period>  rounded{};
                sound.fill(span<double>(exact));
                std::transform(exact.begin(), exact.end(), rounded.begin(),
                               [](double v) { return static_cast<float>(v); });
                return rounded;
            }();
            return period;
        }

        std::size_t m_at = 0;
    };

    constexpr std::size_t k_before = k_emulated ? 8 : 50;   ///< results ahead of the bad samples
    constexpr std::size_t k_after  = k_emulated ? 12 : 250; ///< results from the first that holds one

    /// What a run of bad samples left of the `k_after` results from the first that holds one.
    struct harm {
        std::size_t none   = 0;     ///< those with no pitch
        std::size_t off    = 0;     ///< those with none, or over 5 cents from the saw
        bool        ended  = false; ///< whether the last of them reads the saw again
        bool        finite = false; ///< whether the last call's frames to the detector were finite
        bool        mended = false; ///< whether a reset then brought the saw's pitch back
    };

    /// The saw through `chain`: `k_before` results, then `k_after` whose first call opens with `run`
    /// frames of `value` in the saw's place, then a reset and 8 results more.
    template <typename Listener>
    harm harm_of(Listener& chain, float value, std::size_t run) {
        const auto        held  = std::make_unique<frames>();
        const std::size_t count = chain.call_frames;
        steady_saw        saw;
        result            last{};
        for (std::size_t hop = 0; hop < k_before; ++hop) {
            last = chain.hear(saw.next(*held, count));
        }
        EXPECT_TRUE(reads(last, 80.0, 5.0)) << "ahead of the bad samples the saw is read";
        harm left;
        for (std::size_t hop = 0; hop < k_after; ++hop) {
            const span<float> in = saw.next(*held, count);
            if (hop == 0) {
                std::fill(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(run), value);
            }
            last = chain.hear(in);
            left.none += last.period > 0.0F ? 0U : 1U;
            left.off += reads(last, 80.0, 5.0) ? 0U : 1U;
        }
        left.ended  = reads(last, 80.0, 5.0);
        left.finite = chain.heard_finite();
        chain.reset();
        for (std::size_t hop = 0; hop < 8; ++hop) {
            last = chain.hear(saw.next(*held, count));
        }
        left.mended = reads(last, 80.0, 5.0);
        return left;
    }

    /// `harm_of` through the chain and through the chain with no `sanitize`, printed.
    struct harms {
        harm with;
        harm without;
    };

    harms harms_of(const char* what, float value, std::size_t run) {
        auto  whole = whole_chain<4>();
        auto  bare  = chain_with_no_sanitize();
        harms left{harm_of(whole, value, run), harm_of(bare, value, run)};
        std::printf("[ measured ] %s in a saw at 150 Hz: of the %u results after, with sanitize %u have no pitch and "
                    "%u are not within 5 cents, without it %u and %u\n",
                    what, shown(k_after), shown(left.with.none), shown(left.with.off), shown(left.without.none),
                    shown(left.without.off));
        return left;
    }

    // One sample that is not finite. With no `sanitize` it stays in the recursive filters ahead of the
    // detector, which then hear nothing finite: no result has a pitch until the chain is reset. With
    // `sanitize` no result is touched.
    // @relation(CTN-YIN-039, scope=function)
    TEST(yin_limits, ANaNWithoutSanitize) {
        const std::array<float, 2> bad{std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()};
        const std::array<const char*, 2> name{"a NaN", "an infinity"};
        for (std::size_t i = 0; i < sized(2, 1); ++i) {
            const harms left = harms_of(name[i], bad[i], 1);
            EXPECT_EQ(left.without.none, k_after) << name[i];
            EXPECT_FALSE(left.without.finite) << name[i];
            EXPECT_TRUE(left.without.mended) << name[i];
            EXPECT_EQ(left.with.off, 0U) << name[i];
            EXPECT_TRUE(left.with.finite) << name[i];
        }
    }

    // A finite spike of 100, a thousand times the saw, costs three results or so with `sanitize` or
    // without, and the chain then reads the saw again with no reset.
    // @relation(CTN-YIN-039, scope=function)
    TEST(yin_limits, AFiniteSpikeCostsThreeResults) {
        const harms left = harms_of("a spike of 100", 100.0F, 1);
        for (const harm& one : {left.with, left.without}) {
            EXPECT_GE(one.off, 2U);
            EXPECT_LE(one.off, 4U);
            EXPECT_TRUE(one.ended);
            EXPECT_TRUE(one.finite);
        }
        EXPECT_EQ(left.with.off, left.without.off);
    }

    // Two samples running of 3e38, or four of 2e38, overflow the recursive filters, which `sanitize`
    // does not prevent since each sample is finite: the detector hears nothing finite from then on, and
    // no result has a pitch until a reset.
    // @relation(CTN-YIN-040, scope=function)
    TEST(yin_limits, HugeSamplesNeedAReset) {
        const std::array<float, 2>       value{3e38F, 2e38F};
        const std::array<std::size_t, 2> run{2, 4};
        const std::array<const char*, 2> name{"two samples of 3e38", "four samples of 2e38"};
        for (std::size_t i = 0; i < sized(2, 1); ++i) {
            const harms left = harms_of(name[i], value[i], run[i]);
            for (const harm& one : {left.with, left.without}) {
                EXPECT_EQ(one.none, k_after) << name[i];
                EXPECT_FALSE(one.finite) << name[i];
                EXPECT_TRUE(one.mended) << name[i];
            }
        }
    }

#if !defined(CATENAE_TEST_EMULATED)

    // What does not overflow them: one sample at the largest value a float has, and 64 running of 1e38.
    // Each costs seven results or so, and the chain then reads the saw again with no reset.
    // @relation(CTN-YIN-040, scope=function)
    TEST(yin_limits, HugeSamplesThatDoNotOverflow) {
        const std::array<float, 2>       value{std::numeric_limits<float>::max(), 1e38F};
        const std::array<std::size_t, 2> run{1, 64};
        const std::array<const char*, 2> name{"one sample of the largest float", "64 samples of 1e38"};
        for (std::size_t i = 0; i < 2; ++i) {
            const harms left = harms_of(name[i], value[i], run[i]);
            for (const harm& one : {left.with, left.without}) {
                EXPECT_GE(one.none, 5U) << name[i];
                EXPECT_LE(one.none, 9U) << name[i];
                EXPECT_TRUE(one.finite) << name[i];
                EXPECT_TRUE(one.ended) << name[i];
            }
        }
    }


    // --- What the hosted legs alone run ----------------------------------------------------------

    /// How results fell against a true pitch: with none, gross (over 316 cents from it either way) and
    /// right, and the worst of the right ones, in cents.
    struct tally {
        std::size_t none  = 0;
        std::size_t gross = 0;
        std::size_t right = 0;
        double      worst = 0.0;

        void add(const result& got, double truth) noexcept {
            if (!(got.period > 0.0F)) {
                ++none;
                return;
            }
            const double off = std::fabs(cents_above(static_cast<double>(got.period), truth));
            if (off > 316.0) {
                ++gross;
                return;
            }
            ++right;
            worst = std::max(worst, off);
        }

        std::size_t all() const noexcept {
            return none + gross + right;
        }
    };

    /// `count` pitches spread evenly, by ratio, through a band from `low` hertz whose top is e to the
    /// `span_ln` times it: the `i`th.
    double pitch_of(double low, double span_ln, std::size_t i, std::size_t count) noexcept {
        return low * exp_of(span_ln * (static_cast<double>(i) + 0.5) / static_cast<double>(count));
    }

    /// The bands steady tones are counted in: 41 to 200, 200 to 800 and 800 to 2000 Hz.
    struct band {
        double low;
        double span_ln;
    };

    constexpr double k_ln2            = 0.693147180559945309417;
    constexpr double k_ln_200_over_41 = 1.5847452998437288;
    static_assert(41.0 * exp_of(k_ln_200_over_41) > 199.999999 && 41.0 * exp_of(k_ln_200_over_41) < 200.000001,
                  "the logarithm of 200 / 41");

    constexpr std::array<band, 3> k_bands{
        {{41.0, k_ln_200_over_41}, {200.0, 2.0 * k_ln2}, {800.0, k_ln10 - 2.0 * k_ln2}}};


    // --- Noise under a tone ----------------------------------------------------------------------

    constexpr std::array<double, 4> k_over{{4.0, 2.0, 0.0, -3.0}}; ///< a tone's level over the noise, dB

    using whole_by_4 = decltype(whole_chain<4>());

    /// One saw between 110 and 880 Hz over white noise to 24 kHz, 0.2 s of it, through a chain for each
    /// level of `k_over`, each with the same saw and the same noise: the last result of each, tallied.
    void tone_in_noise(draws& drawn, std::vector<whole_by_4>& chains, frames& held, std::array<tally, 4>& cells) {
        const double          hertz = 110.0 * exp_of(3.0 * k_ln2 * drawn.uniform());
        partials              sound = sound_of(wave::saw, hertz, 48000.0, drawn);
        const double          rms   = std::sqrt(sound.power());
        const std::size_t     count = whole_by_4::call_frames;
        std::array<result, 4> last{};
        for (whole_by_4& chain : chains) {
            chain.reset();
        }
        for (std::size_t hop = 0; hop < 20; ++hop) {
            sound.fill(span<double>(held.sound.data(), count));
            std::generate(held.noise.begin(), held.noise.begin() + static_cast<std::ptrdiff_t>(count),
                          [&drawn] { return drawn.normal(); });
            for (std::size_t k = 0; k < chains.size(); ++k) {
                const double scale = rms * amplitude_of(-k_over[k]);
                for (std::size_t i = 0; i < count; ++i) {
                    held.given[i] = static_cast<float>(held.sound[i] + scale * held.noise[i]);
                }
                last[k] = chains[k].hear(span<const float>(held.given.data(), count));
            }
        }
        for (std::size_t k = 0; k < chains.size(); ++k) {
            cells[k].add(last[k], 12000.0 / hertz);
        }
    }

    // 200 saws, each at a pitch drawn between 110 and 880 Hz, over white noise of the host's whole band.
    // At 4 dB over the noise every one is read right. At 0 dB many are read wrong and many have no
    // pitch. At 3 dB under it none has a pitch: with no dip under the threshold the detector gives none,
    // and not its best guess.
    // @relation(CTN-YIN-029, scope=function)
    TEST(yin_limits, NoiseUnderATone) {
        constexpr std::size_t   tones = 200;
        draws                   drawn(0x30B4A697U);
        const auto              held = std::make_unique<frames>();
        std::vector<whole_by_4> chains;
        for (std::size_t k = 0; k < k_over.size(); ++k) {
            chains.push_back(whole_chain<4>());
        }
        std::array<tally, 4> cells{};
        for (std::size_t i = 0; i < tones; ++i) {
            tone_in_noise(drawn, chains, *held, cells);
        }
        for (std::size_t k = 0; k < k_over.size(); ++k) {
            std::printf(
                "[ measured ] a saw %+.0f dB over white noise to 24 kHz, %u tones from 110 to 880 Hz: %u with no "
                "pitch, %u right, %u wrong\n",
                k_over[k], shown(tones), shown(cells[k].none), shown(cells[k].right), shown(cells[k].gross));
        }
        EXPECT_EQ(cells[0].right, tones);
        EXPECT_GE(cells[1].right, tones - 10);
        EXPECT_GE(cells[2].none, 15U);
        EXPECT_LE(cells[2].none, 70U);
        EXPECT_GE(cells[2].gross, 40U);
        EXPECT_LE(cells[2].gross, 110U);
        EXPECT_GE(cells[2].right, 60U);
        EXPECT_LE(cells[2].right, 130U);
        EXPECT_EQ(cells[3].none, tones);
    }


    // --- Noise of a narrow band ------------------------------------------------------------------

    /// A resonance at `centre` cycles a frame: the two-pole band-pass of gain 1 at its centre, the
    /// bilinear transform's of 1 / (1 + j Q (f / f0 - f0 / f)), as R. Bristow-Johnson's Audio EQ Cookbook
    /// has it.
    class resonance {
      public:
        resonance(double centre, double q) noexcept {
            const angle  at    = angle_of(centre);
            const double alpha = at.sine / (2.0 * q);
            m_b                = alpha / (1.0 + alpha);
            m_a1               = -2.0 * at.cosine / (1.0 + alpha);
            m_a2               = (1.0 - alpha) / (1.0 + alpha);
        }

        double next(double x) noexcept {
            const double y = m_b * (x - m_x2) - m_a1 * m_y1 - m_a2 * m_y2;
            m_x2           = m_x1;
            m_x1           = x;
            m_y2           = m_y1;
            m_y1           = y;
            return y;
        }

      private:
        double m_b  = 0.0;
        double m_a1 = 0.0;
        double m_a2 = 0.0;
        double m_x1 = 0.0;
        double m_x2 = 0.0;
        double m_y1 = 0.0;
        double m_y2 = 0.0;
    };

    constexpr std::size_t k_noises = 7;
    constexpr std::size_t k_call   = whole_by_4::call_frames;

    constexpr std::array<const char*, k_noises> k_noise_names{
        {"white", "pink", "brown", "500 Hz, Q 5", "500 Hz, Q 20", "1000 Hz, Q 20", "200 Hz, Q 20"}};

    /// Seven noises at 48 kHz, a call at a time: white, of rms 0.1; catenae's pink noise, of the same
    /// rms; brown, the white through a pole at 20 Hz; and the white through four resonances.
    class noises {
      public:
        noises() noexcept {
            m_pink.reset(m_pink_state);
        }

        void next(std::array<std::array<float, k_call>, k_noises>& out) noexcept {
            m_pink.generate(m_pink_state, span<float>(out[1]));
            for (std::size_t i = 0; i < k_call; ++i) {
                const double white = 0.1 * m_drawn.normal();
                m_brown            = k_leak * m_brown + white;
                out[0][i]          = static_cast<float>(white);
                out[2][i]          = static_cast<float>(m_brown * k_level);
                for (std::size_t r = 0; r < m_resonances.size(); ++r) {
                    out[3 + r][i] = static_cast<float>(m_resonances[r].next(white));
                }
            }
        }

      private:
        static constexpr double k_leak  = 1.0 - k_two_pi * 20.0 / 48000.0; ///< a pole at 20 Hz
        static constexpr double k_level = 0.0723; ///< sqrt(1 - k_leak^2): the brown noise at the white's rms

        draws                                m_drawn{0x31C8D2B5U};
        catenae::pink_noise<float, 1>        m_pink{};
        catenae::pink_noise<float, 1>::state m_pink_state{};
        double                               m_brown = 0.0;
        std::array<resonance, 4>             m_resonances{
                        {{500.0 / 48000.0, 5.0}, {500.0 / 48000.0, 20.0}, {1000.0 / 48000.0, 20.0}, {200.0 / 48000.0, 20.0}}};
    };

    // 20 s of noise alone, 2,000 results of each. Noise through a resonance of Q 20 is given a pitch
    // in about a quarter of them, and in most of them at a threshold of 0.2. White, pink and brown
    // noise, and a resonance of Q 5, are given none.
    // @relation(CTN-YIN-030, scope=function)
    TEST(yin_limits, NarrowNoiseHasAPitch) {
        constexpr std::size_t   results = 2000;
        std::vector<whole_by_4> chains;
        for (std::size_t k = 0; k < k_noises; ++k) {
            chains.push_back(whole_chain<4>());
        }
        auto lax = whole_chain<4>(
            usual::from_spec(catinuum::yin_spec<float>{}.with_highest(0.175F).with_threshold(0.2F)).value());
        const auto                        made = std::make_unique<noises>();
        const auto                        held = std::make_unique<std::array<std::array<float, k_call>, k_noises>>();
        std::array<std::size_t, k_noises> pitched{};
        std::size_t                       more = 0;
        for (std::size_t hop = 0; hop < results; ++hop) {
            made->next(*held);
            for (std::size_t k = 0; k < k_noises; ++k) {
                pitched[k] += chains[k].hear(span<const float>((*held)[k])).period > 0.0F ? 1U : 0U;
            }
            more += lax.hear(span<const float>((*held)[5])).period > 0.0F ? 1U : 0U;
        }
        for (std::size_t k = 0; k < k_noises; ++k) {
            std::printf("[ measured ] noise alone, %s: %u results of %u have a pitch\n", k_noise_names[k],
                        shown(pitched[k]), shown(results));
        }
        std::printf("[ measured ] noise alone, %s, at a threshold of 0.2: %u results of %u have a pitch\n",
                    k_noise_names[5], shown(more), shown(results));
        for (std::size_t k = 0; k < 4; ++k) {
            EXPECT_EQ(pitched[k], 0U) << k_noise_names[k];
        }
        for (std::size_t k = 4; k < k_noises; ++k) {
            EXPECT_GE(pitched[k], 300U) << k_noise_names[k];
            EXPECT_LE(pitched[k], 700U) << k_noise_names[k];
        }
        EXPECT_GE(more, 1400U);
    }


    // --- A weak first partial --------------------------------------------------------------------

    /// 24 weak saws through a band, clean, at a host's rate through its chain by `Factor` to a detector:
    /// the last ten of each one's 16 results.
    template <std::size_t Factor>
    tally weak_saws(double rate, const band& through, draws& drawn, const usual& heard = detector()) {
        auto       chain = whole_chain<Factor>(heard);
        const auto held  = std::make_unique<frames>();
        tally      cell;
        for (std::size_t i = 0; i < 24; ++i) {
            const double hertz = pitch_of(through.low, through.span_ln, i, 24);
            partials     sound = sound_of(wave::weak, hertz, rate, drawn);
            chain.reset();
            for (std::size_t hop = 0; hop < 16; ++hop) {
                const result got = chain.hear(next_call(sound, *held, chain.call_frames));
                if (hop >= 6) {
                    cell.add(got, rate / static_cast<double>(Factor) / hertz);
                }
            }
        }
        return cell;
    }

    constexpr std::uint32_t k_weak_seed     = 0x33E9F1A7U;
    constexpr std::uint32_t k_weak_low_seed = 0x33B5D0C3U; ///< the phases of the weak saws under 200 Hz

    /// The weak saws of each band at one rate, printed and held to the limit. Those from 41 to 200 Hz
    /// have phases from a sequence of their own.
    template <std::size_t Factor>
    void weak_saws_at(double rate) {
        draws       drawn_low(k_weak_low_seed);
        draws       drawn(k_weak_seed);
        const tally low   = weak_saws<Factor>(rate, k_bands[0], drawn_low);
        const tally below = weak_saws<Factor>(rate, k_bands[1], drawn);
        const tally above = weak_saws<Factor>(rate, k_bands[2], drawn);
        std::printf(
            "[ measured ] a first partial 40 dB under a saw's, %.0f Hz by %u: from 41 to 200 Hz %u gross and %u "
            "with no pitch of %u, the rest within %.2f cents; from 200 to 800 Hz %u gross and %u with no pitch "
            "of %u, the rest within %.2f cents; from 800 to 2000 Hz %u gross and %u with no pitch of %u\n",
            rate, shown(Factor), shown(low.gross), shown(low.none), shown(low.all()), low.worst, shown(below.gross),
            shown(below.none), shown(below.all()), below.worst, shown(above.gross), shown(above.none),
            shown(above.all()));
        EXPECT_EQ(low.all(), 240U) << rate;
        EXPECT_EQ(low.right, low.all()) << rate;
        EXPECT_LT(low.worst, 1.0) << rate;
        EXPECT_EQ(below.right, below.all()) << rate;
        EXPECT_LT(below.worst, 1.0) << rate;
        EXPECT_EQ(above.none, 0U) << rate;
        EXPECT_GE(above.gross, 20U) << rate;
        EXPECT_LE(above.gross, 65U) << rate;
    }

    // A saw whose first partial is 40 dB under its place, at each of the nine rates. From 800 to 2000 Hz
    // an eighth to a fifth of the results are gross, by rate; below 800 Hz none is, from 41 to 200 Hz
    // or from 200 to 800 Hz, and each is read within a cent.
    // @relation(CTN-YIN-032, scope=function)
    TEST(yin_limits, AWeakFundamentalAbove800Hz) {
        weak_saws_at<2>(22050.0);
        weak_saws_at<2>(24000.0);
        weak_saws_at<3>(32000.0);
        weak_saws_at<4>(44100.0);
        weak_saws_at<4>(48000.0);
        weak_saws_at<8>(88200.0);
        weak_saws_at<8>(96000.0);
        weak_saws_at<16>(176400.0);
        weak_saws_at<16>(192000.0);
    }

    // Giving the highest pitch matters to such a sound: with the search from a lag of 2 frames, more of
    // the same tones from 800 to 2000 Hz are gross at 48 kHz than with the highest pitch given.
    // @relation(CTN-YIN-032, scope=function)
    TEST(yin_limits, AWeakFundamentalWithNoHighestPitchGiven) {
        draws first(k_weak_seed);
        draws again(k_weak_seed);
        static_cast<void>(weak_saws<4>(48000.0, k_bands[1], first));
        static_cast<void>(weak_saws<4>(48000.0, k_bands[1], again));
        const tally given = weak_saws<4>(48000.0, k_bands[2], first);
        const tally open =
            weak_saws<4>(48000.0, k_bands[2], again, usual::from_spec(catinuum::yin_spec<float>{}).value());
        std::printf(
            "[ measured ] a first partial 40 dB under a saw's, 800 to 2000 Hz at 48 kHz: %u gross of %u with the "
            "highest pitch given, %u with none given\n",
            shown(given.gross), shown(given.all()), shown(open.gross));
        EXPECT_GE(open.gross, given.gross + 10);
    }


    // --- With no low-pass ------------------------------------------------------------------------

    /// The chain by 4 with no low-pass.
    auto chain_with_no_low_pass() {
        return listen<4>(catenae::sanitize<float, 1>{} | catenae::iir_down_by<float, 1, 4>{}
                         | catenae::tap{detector()});
    }

    /// How one band's tones fell through the chain and through the chain with no low-pass.
    struct brightness {
        tally with;
        tally without;
    };

    /// 24 sounds through a band at 48 kHz, clean, each through both chains: the last of 16 results.
    brightness bright_sounds(wave kind, const band& through, draws& drawn) {
        auto       whole = whole_chain<4>();
        auto       bare  = chain_with_no_low_pass();
        const auto held  = std::make_unique<frames>();
        brightness cell;
        for (std::size_t i = 0; i < 24; ++i) {
            const double hertz = pitch_of(through.low, through.span_ln, i, 24);
            partials     sound = sound_of(kind, hertz, 48000.0, drawn);
            result       with{};
            result       without{};
            whole.reset();
            bare.reset();
            for (std::size_t hop = 0; hop < 16; ++hop) {
                const span<const float> in = next_call(sound, *held, k_call);
                with                       = whole.hear(in);
                without                    = bare.hear(in);
            }
            cell.with.add(with, 12000.0 / hertz);
            cell.without.add(without, 12000.0 / hertz);
        }
        return cell;
    }

    constexpr std::array<const char*, 3> k_band_names{{"41 to 200", "200 to 800", "800 to 2000"}};

    /// A band's sounds through both chains, printed. With the low-pass every one is read right, within a cent.
    brightness bright_band(wave kind, std::size_t i, draws& drawn) {
        const brightness cell = bright_sounds(kind, k_bands[i], drawn);
        std::printf("[ measured ] a %s, %s Hz, 24 pitches: with no low-pass %u have no pitch and %u are gross, the "
                    "rest within %.2f cents; with it %u and %u, within %.2f\n",
                    kind == wave::pulse ? "pulse" : "saw", k_band_names[i], shown(cell.without.none),
                    shown(cell.without.gross), cell.without.worst, shown(cell.with.none), shown(cell.with.gross),
                    cell.with.worst);
        EXPECT_EQ(cell.with.right, 24U) << k_band_names[i];
        EXPECT_LT(cell.with.worst, 1.0) << k_band_names[i];
        return cell;
    }

    // Pulses, clean, 24 pitches a band. With no low-pass ahead of the detector they are misread in every
    // band: low ones have no pitch or a wrong one, and above 200 Hz about half are gross.
    // @relation(CTN-YIN-038, scope=function)
    TEST(yin_limits, WithoutTheLowPass) {
        draws            drawn(0x38A1B2C3U);
        const brightness low  = bright_band(wave::pulse, 0, drawn);
        const brightness mid  = bright_band(wave::pulse, 1, drawn);
        const brightness high = bright_band(wave::pulse, 2, drawn);
        EXPECT_GE(low.without.none, 4U);
        EXPECT_GE(low.without.none + low.without.gross, 6U);
        EXPECT_LE(low.without.none + low.without.gross, 16U);
        EXPECT_GE(mid.without.gross, 8U);
        EXPECT_LE(mid.without.gross, 18U);
        EXPECT_GE(high.without.gross, 9U);
        EXPECT_LE(high.without.gross, 19U);
    }

    // Saws, the same pitches. With no low-pass none is gross, and the period is read less well: within 16
    // cents from 800 to 2000 Hz where with it every one is within a cent.
    // @relation(CTN-YIN-038, scope=function)
    TEST(yin_limits, ASawWithoutTheLowPass) {
        draws drawn(0x38A1B2C3U);
        for (std::size_t i = 0; i < k_bands.size(); ++i) {
            const brightness cell = bright_band(wave::saw, i, drawn);
            EXPECT_EQ(cell.without.right, 24U) << k_band_names[i];
            EXPECT_GT(cell.without.worst, 4.0 * cell.with.worst) << k_band_names[i];
            if (i == 2) {
                EXPECT_GT(cell.without.worst, 4.0);
                EXPECT_LT(cell.without.worst, 16.0);
            }
        }
    }

#endif // CATENAE_TEST_EMULATED

} // namespace
