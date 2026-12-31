/// @file test_yin_accuracy.cpp
/// @brief What the pitch detector reads behind the chain a caller puts ahead of it, and its range and its
/// levels: steady tones at the nine rates, the instant a result describes, a tone above the range and one
/// below it, a tone far under a constant, the period against a dense search of the same read, and the
/// levels float reads (include/catinuum/yin.h).
//
// Copyright 2026 Timothy Place
//
// A line that opens "[ measured ]" is what this run measured of a number requirements/yin.sdoc quotes.
// Every signal is made here. A tone's sine is a series of sums and products and its noise is xorshift's,
// so what the detector alone is given is the same bits on every target. The chain's low-pass is designed
// with the maths library, and so are a glide's and a fade's curves: what stands behind the chain is held
// to ranges. The nine rates, and a sine in noise against the dense search, run on the hosted legs alone;
// of each scan and each sweep a board runs a stride, and the test says which.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae/iir_cascade.h"
#include "catenae/rms_meter.h"
#include "catenae/sanitize.h"
#include "catenae/tap.h"
#include "catenae/xorshift.h"
#include "catenae_test/floating_point.h"
#include "catinuum/yin.h"

namespace {

    using catenae::span;

    using usual  = catinuum::yin<float, 1, 300, 120, 360>;  ///< the detector the requirements speak of
    using golden = catinuum::yin<double, 1, 300, 120, 360>; ///< the same in double

    constexpr std::size_t k_hop      = usual::hop_frames;
    constexpr std::size_t k_window   = usual::window_frames;
    constexpr std::size_t k_longest  = 300;
    constexpr std::size_t k_lags     = k_longest + 9; ///< the last lag a result's sums hold
    constexpr double      k_two_pi   = 6.283185307179586476925;
    constexpr double      k_log_two  = 0.693147180559945309417;
    constexpr double      k_highest  = 0.175; ///< the highest pitch the pages give, cycles per sample
    constexpr double      k_wrong    = 50.0;  ///< cents past which a pitch is another's
    constexpr double      k_gross    = 316.0; ///< cents past which a pitch is gross
    constexpr std::size_t k_settling = 6;     ///< hops after which a result rests on no frame before reset

#if defined(CATENAE_TEST_EMULATED)
    constexpr bool k_emulated = true; // under an emulator a scan strides, and its test says so
#else
    constexpr bool k_emulated = false;
#endif

    static_assert(k_settling * k_hop >= k_window + k_lags, "six hops hold every frame a result rests on");


    // --- The signals -----------------------------------------------------------------------------

    /// A sine and a cosine.
    struct turned {
        double sine;
        double cosine;
    };

    /// The sine and cosine of `turns` whole turns, 0 or more, by their series about the nearest quarter
    /// turn: sums and products alone, so the same bits wherever a double is IEEE's and nothing is fused.
    turned turn_of(double turns) noexcept {
        const double part    = turns - static_cast<double>(static_cast<std::int64_t>(turns));
        const int    quarter = static_cast<int>(part * 4.0 + 0.5);
        const double angle   = (part - 0.25 * quarter) * k_two_pi; // within an eighth of a turn
        const double square  = angle * angle;
        double       sine    = angle;
        double       cosine  = 1.0;
        double       odd     = angle;
        double       even    = 1.0;
        for (int n = 1; n <= 9; ++n) {
            even *= -square / static_cast<double>((2 * n - 1) * (2 * n));
            odd *= -square / static_cast<double>((2 * n) * (2 * n + 1));
            cosine += even;
            sine += odd;
        }
        switch (quarter % 4) {
        case 0:
            return {sine, cosine};
        case 1:
            return {cosine, -sine};
        case 2:
            return {-sine, -cosine};
        default:
            return {-cosine, sine};
        }
    }

    /// Draws from xorshift32, the same on every target.
    class draws {
      public:
        /// The sequence of `seed`, 1 or more.
        explicit draws(std::size_t seed) noexcept
        : m_word{catenae::xorshift32_start(0, seed)} {
            for (int i = 0; i < 8; ++i) {
                static_cast<void>(catenae::xorshift32_next(m_word));
            }
        }

        /// A number on [0, 1).
        double unit() noexcept {
            return static_cast<double>(catenae::xorshift32_next(m_word) >> 8U) * catenae::xorshift_unit;
        }

        /// A number inside (-1, 1), uniform about 0.
        double centred() noexcept {
            return static_cast<double>(catenae::xorshift32_centred(m_word)) * catenae::xorshift_unit;
        }

      private:
        std::uint32_t m_word;
    };

    /// The waves a tone has the partials of.
    enum class wave { sine, saw, pulse };

    const char* name_of(wave kind) noexcept {
        return kind == wave::sine ? "sine" : (kind == wave::saw ? "saw" : "pulse");
    }

    /// A sound of partials at whole multiples of its first: a sine has the first alone, a saw partial h at
    /// 1 / h of the first's level, a pulse all at one level. Each stands at a phase `phases` draws; with
    /// none they are in phase and the sound is the wave itself, a saw's partials sines and a pulse's
    /// cosines.
    class voice {
      public:
        voice(wave kind, std::size_t partials, draws* phases, double level = 0.1) {
            const std::size_t held = kind == wave::sine ? 1 : std::max<std::size_t>(partials, 1);
            for (std::size_t h = 1; h <= held; ++h) {
                const double a  = kind == wave::saw ? level / static_cast<double>(h) : level;
                const double at = phases != nullptr ? phases->unit() : (kind == wave::pulse ? 0.25 : 0.0);
                const turned t  = turn_of(at);
                m_along.push_back(a * t.cosine);
                m_across.push_back(a * t.sine);
            }
        }

        /// The sound where its first partial has made `turns` turns, 0 or more.
        double at(double turns) const noexcept {
            const turned first = turn_of(turns);
            double       re    = 1.0;
            double       im    = 0.0;
            double       sum   = 0.0;
            for (std::size_t i = 0; i < m_along.size(); ++i) {
                const double next = re * first.cosine - im * first.sine;
                im                = re * first.sine + im * first.cosine;
                re                = next;
                sum += m_along[i] * im + m_across[i] * re;
            }
            return sum;
        }

      private:
        std::vector<double> m_along;  ///< each partial's level times its phase's cosine
        std::vector<double> m_across; ///< and times its sine
    };

    /// `tone` with white noise 20 dB under it: uniform draws at a hundredth of its mean square.
    std::vector<float> with_noise(const std::vector<float>& tone, draws& rng) {
        double squares = 0.0;
        for (const float v : tone) {
            squares += static_cast<double>(v) * static_cast<double>(v);
        }
        const double       scale = std::sqrt(3.0 * squares / static_cast<double>(tone.size()) / 100.0);
        std::vector<float> noisy(tone.size());
        for (std::size_t n = 0; n < tone.size(); ++n) {
            noisy[n] = static_cast<float>(static_cast<double>(tone[n]) + scale * rng.centred());
        }
        return noisy;
    }

    /// The partials of a sound at `hz` that lie under the lower of 20 kHz and 0.45 of `rate`.
    std::size_t partials_of(double hz, double rate) noexcept {
        return static_cast<std::size_t>(std::min(20000.0, 0.45 * rate) / hz);
    }

    /// A count as printf takes it on every target: newlib's reads no `%zu`.
    unsigned long count(std::size_t n) noexcept {
        return static_cast<unsigned long>(n);
    }

    /// How far `period` reads from `truth`, in cents: above 0 where it reads sharp.
    double cents_of(double period, double truth) noexcept {
        return 1200.0 * std::log2(truth / period);
    }


    // --- The detector alone ----------------------------------------------------------------------

    /// A detector and its state, at rest: what a signal given to the detector itself is run through.
    template <typename Detector>
    class alone {
      public:
        using sample = typename Detector::input_port::value_type;
        using result = typename Detector::result_type::value_type;

        explicit alone(const Detector& detector)
        : m_detector{detector}
        , m_state{std::make_unique<typename Detector::state>()} {}

        /// The latest result after `frames` more frames of `source`, which gives frame n from the reset
        /// on, a hop a call.
        template <typename Source>
        result hear(std::size_t frames, const Source& source) {
            std::array<sample, k_hop> buffer{};
            for (std::size_t done = 0; done < frames;) {
                const std::size_t n = std::min(k_hop, frames - done);
                for (std::size_t i = 0; i < n; ++i) {
                    buffer[i] = static_cast<sample>(source(m_heard + i));
                }
                m_detector.analyze(*m_state, span<const sample>(buffer.data(), n));
                done += n;
                m_heard += n;
            }
            return m_detector.result(*m_state)[0];
        }

        /// Back to rest: all zero.
        void rest() noexcept {
            std::memset(static_cast<void*>(m_state.get()), 0, sizeof(typename Detector::state));
            m_heard = 0;
        }

      private:
        Detector                                  m_detector;
        std::unique_ptr<typename Detector::state> m_state;
        std::size_t                               m_heard = 0;
    };

    /// The detector of a highest pitch, at the paper's threshold, as far down as the type goes.
    template <typename Detector>
    Detector detector_of(double highest) {
        using real      = typename Detector::input_port::value_type;
        const auto made = Detector::from_spec(catinuum::yin_spec<real>{}.with_highest(static_cast<real>(highest)));
        EXPECT_TRUE(made.has_value());
        return *made;
    }


    // --- The chain -------------------------------------------------------------------------------

    /// The chain a caller puts ahead of the detector: `sanitize`, the recursive decimator by `Factor`, a
    /// low-pass of second order at 0.2 cycles per sample of the detector's rate, and the detector's tap.
    template <std::size_t Factor>
    auto chain_by(const usual& detector) {
        const auto low = catenae::butterworth_design<float, 2>::from_spec(catenae::butterworth_spec{}.with_cutoff(0.2));
        EXPECT_TRUE(low.has_value());
        return catenae::sanitize<float, 1>{} | catenae::iir_down_by<float, 1, Factor, catenae::economy>{}
               | catenae::butterworth<float, 1, 2>{*low} | catenae::tap{detector};
    }

    /// The chain by `Factor` with its memory, reset: given a hop of the detector's frames a call, `Factor`
    /// times as many of its own, so that each call completes one result.
    template <std::size_t Factor>
    class behind {
      public:
        using chain_type = decltype(chain_by<Factor>(std::declval<const usual&>()));

        static constexpr std::size_t call_frames = Factor * k_hop; ///< the chain's frames a call

        explicit behind(const usual& detector)
        : m_chain{chain_by<Factor>(detector)}
        , m_memory{std::make_unique<catenae::memory_of<chain_type>>()}
        , m_in(call_frames)
        , m_heard(chain_type::max_outputs_for(call_frames)) {
            m_chain.reset(m_memory->state);
        }

        /// The result the next hop completes; `source` gives the chain's frame n from the reset on.
        template <typename Source>
        catinuum::yin_result<float> hop(const Source& source) {
            for (std::size_t i = 0; i < call_frames; ++i) {
                m_in[i] = static_cast<float>(source(m_given + i));
            }
            m_given += call_frames;
            const std::size_t made =
                m_chain.process(m_memory->state, m_memory->workspace, span<const float>(m_in.data(), m_in.size()),
                                span<float>(m_heard.data(), m_heard.size()));
            const auto& held = catenae::stage<usual>(m_chain);
            const auto& st   = chain_type::template stage_state<usual>(m_memory->state);
            ++m_hops;
            EXPECT_EQ(made, k_hop);
            EXPECT_EQ(held.results_ready(st), m_hops);
            return held.result(st)[0];
        }

        /// What the last hop gave the detector: `k_hop` frames at its rate.
        const std::vector<float>& heard() const noexcept {
            return m_heard;
        }

        /// The frames the chain delays what the detector hears, at the detector's rate.
        catenae::stage_latency delay() const noexcept {
            return m_chain.template latency_before<usual>();
        }

      private:
        chain_type                                      m_chain;
        std::unique_ptr<catenae::memory_of<chain_type>> m_memory;
        std::vector<float>                              m_in;
        std::vector<float>                              m_heard;
        std::size_t                                     m_given = 0;
        std::uint32_t                                   m_hops  = 0;
    };

    /// What a set of results came to against the pitch each should read.
    struct tally {
        std::size_t results = 0;
        std::size_t none    = 0;   ///< with no pitch
        std::size_t gross   = 0;   ///< over 316 cents out
        double      worst   = 0.0; ///< of the rest, cents
        double      squares = 0.0; ///< of the rest's cents

        void add(double period, double truth) noexcept {
            ++results;
            if (!(period > 0.0)) {
                ++none;
                return;
            }
            const double off = std::fabs(cents_of(period, truth));
            if (off > k_gross) {
                ++gross;
                return;
            }
            worst = std::max(worst, off);
            squares += off * off;
        }

        double rms() const noexcept {
            const std::size_t fine = results - none - gross;
            return fine > 0 ? std::sqrt(squares / static_cast<double>(fine)) : 0.0;
        }
    };


    // --- Steady tones ----------------------------------------------------------------------------

#if !defined(CATENAE_TEST_EMULATED) // some 1,300 tones through five chains: the hosted legs' test

    constexpr std::array<std::array<double, 2>, 3> k_bands{{{{41.0, 200.0}}, {{200.0, 800.0}}, {{800.0, 2000.0}}}};
    constexpr std::size_t                          k_pitches = 8;  ///< a band, a sound and a rate
    constexpr std::size_t                          k_hops    = 16; ///< of each tone
    constexpr std::size_t                          k_counted = 10; ///< the last results of each

    /// One tone through the chain by `Factor`: its last results against `truth`, the period in the
    /// detector's frames.
    template <std::size_t Factor>
    void hear_steady(const std::vector<float>& tone, double truth, tally& into) {
        behind<Factor> chain(detector_of<usual>(k_highest));
        for (std::size_t h = 0; h < k_hops; ++h) {
            const auto got = chain.hop([&](std::size_t n) { return tone[n]; });
            if (h >= k_hops - k_counted) {
                into.add(static_cast<double>(got.period), truth);
            }
        }
    }

    /// What steady tones read, by band.
    struct steady_cells {
        std::array<tally, 3> clean{};
        std::array<tally, 3> noisy{};
    };

    /// The tones of one rate behind its chain: a sine, a saw and a pulse at `k_pitches` pitches a band,
    /// spread over the band and each drawn within its share of it, every fourth in phase, each clean and
    /// then with noise 20 dB under.
    template <std::size_t Factor>
    void steady_tones(double rate, draws& rng, steady_cells& cells) {
        const double low = rate / static_cast<double>(Factor);
        for (const wave kind : {wave::sine, wave::saw, wave::pulse}) {
            for (std::size_t band = 0; band < k_bands.size(); ++band) {
                for (std::size_t i = 0; i < k_pitches; ++i) {
                    const double       share = (static_cast<double>(i) + rng.unit()) / static_cast<double>(k_pitches);
                    const double       hz    = k_bands[band][0] * std::pow(k_bands[band][1] / k_bands[band][0], share);
                    const voice        sound(kind, partials_of(hz, rate), i % 4 == 3 ? nullptr : &rng);
                    std::vector<float> tone(k_hops * k_hop * Factor);
                    for (std::size_t n = 0; n < tone.size(); ++n) {
                        tone[n] = static_cast<float>(sound.at(hz / rate * static_cast<double>(n)));
                    }
                    hear_steady<Factor>(tone, low / hz, cells.clean[band]);
                    hear_steady<Factor>(with_noise(tone, rng), low / hz, cells.noisy[band]);
                }
            }
        }
    }

    // The usual detector behind the chain at each of the nine rates: none missed, none gross, each
    // within a cent of its tone clean and within 8 cents over noise 20 dB under.
    // @relation(CTN-YIN-019, scope=function)
    TEST(yin_accuracy, SteadyTonesAtTheNineRates) {
        steady_cells cells;
        draws        rng(19);
        steady_tones<2>(22050.0, rng, cells);
        steady_tones<2>(24000.0, rng, cells);
        steady_tones<3>(32000.0, rng, cells);
        steady_tones<4>(44100.0, rng, cells);
        steady_tones<4>(48000.0, rng, cells);
        steady_tones<8>(88200.0, rng, cells);
        steady_tones<8>(96000.0, rng, cells);
        steady_tones<16>(176400.0, rng, cells);
        steady_tones<16>(192000.0, rng, cells);
        for (std::size_t band = 0; band < k_bands.size(); ++band) {
            const tally& clean = cells.clean[band];
            const tally& noisy = cells.noisy[band];
            std::printf("[ measured ] steady tones, %4.0f to %4.0f Hz, the nine rates, %lu results a cell: clean, "
                        "%lu none, %lu gross, %.2f cents at worst (%.2f rms); 20 dB over noise, %lu none, %lu gross, "
                        "%.2f cents at worst (%.2f rms)\n",
                        k_bands[band][0], k_bands[band][1], count(clean.results), count(clean.none), count(clean.gross),
                        clean.worst, clean.rms(), count(noisy.none), count(noisy.gross), noisy.worst, noisy.rms());
            EXPECT_EQ(clean.results, 9U * 3U * k_pitches * k_counted);
            EXPECT_EQ(noisy.results, 9U * 3U * k_pitches * k_counted);
            EXPECT_EQ(clean.none + clean.gross, 0U);
            EXPECT_EQ(noisy.none + noisy.gross, 0U);
            EXPECT_LT(clean.worst, 1.0);
            EXPECT_LT(noisy.worst, 8.0);
        }
    }

#endif // CATENAE_TEST_EMULATED


    // --- The instant a result describes ------------------------------------------------------------

    /// A pitch that glides: `from` hertz at the start, and `octaves` a second from there, up or down.
    struct glide {
        double from;
        double octaves;

        /// The pitch `seconds` in, hertz.
        double pitch(double seconds) const noexcept {
            return from * std::exp2(octaves * seconds);
        }

        /// The turns its first partial has made by then: the pitch's integral.
        double turns(double seconds) const noexcept {
            return (pitch(seconds) - from) / (octaves * k_log_two);
        }
    };

    /// What a glide's results came to: against the pitch at the instant each describes, and against the
    /// pitch when it came.
    struct tracked {
        tally       then{};       ///< against the pitch at the instant
        double      signed_sum{}; ///< of the cents against it
        double      late{};       ///< the squares of the cents against the pitch at the result's last frame
        std::size_t pitched{};
    };

    /// A sound gliding through the chain by 4 at 48 kHz for `hops`. A result's instant is
    /// (`Window` - 1 + period) / 2 of the detector's frames before the last it read, and the chain's
    /// delay before that.
    void hear_glide(const voice& sound, const glide& path, std::size_t hops, tracked& into) {
        constexpr double rate = 48000.0;
        behind<4>        chain(detector_of<usual>(k_highest));
        const double     delay = static_cast<double>(chain.delay().nominal);
        for (std::size_t h = 0; h < hops; ++h) {
            const auto got =
                chain.hop([&](std::size_t n) { return sound.at(path.turns(static_cast<double>(n) / rate)); });
            if (h < k_settling) {
                continue;
            }
            const double last   = static_cast<double>((h + 1) * k_hop - 1); // the last frame read
            const double period = static_cast<double>(got.period);
            const double guess  = period > 0.0 ? period : 12000.0 / path.pitch(4.0 * last / rate);
            const double at     = 4.0 * (last - (static_cast<double>(k_window - 1) + guess) / 2.0 - delay);
            const double truth  = 12000.0 / path.pitch(at / rate);
            into.then.add(period, truth);
            if (period > 0.0) {
                const double now = cents_of(period, 12000.0 / path.pitch(4.0 * last / rate));
                into.signed_sum += cents_of(period, truth);
                into.late += now * now;
                ++into.pitched;
            }
        }
    }

    /// One sound's glides along `paths`, `seeds` draws of its phases each: what was measured, and the
    /// checks of it.
    void check_glides(wave kind, const std::vector<glide>& paths, std::size_t hops, std::size_t seeds, draws& rng) {
        std::vector<tracked> rows(paths.size());
        for (std::size_t seed = 0; seed < seeds; ++seed) {
            const voice sound(kind, 15, &rng);
            for (std::size_t i = 0; i < paths.size(); ++i) {
                hear_glide(sound, paths[i], hops, rows[i]);
            }
        }
        for (std::size_t i = 0; i < paths.size(); ++i) {
            const tracked& row     = rows[i];
            const double   pitched = static_cast<double>(row.pitched);
            const double   late    = std::sqrt(row.late / pitched);
            std::printf("[ measured ] a %s gliding %s at 1 octave a second, %lu results: %lu with none, %.2f cents at "
                        "worst from the pitch at the instant (%.2f rms, %+.2f on the mean), and %.1f rms from the "
                        "pitch at the last frame read\n",
                        name_of(kind), paths[i].octaves > 0.0 ? "up" : "down", count(row.then.results),
                        count(row.then.none), row.then.worst, row.then.rms(), row.signed_sum / pitched, late);
            EXPECT_EQ(row.then.results, seeds * (hops - k_settling));
            EXPECT_EQ(row.then.none + row.then.gross, 0U);
            EXPECT_LT(row.then.worst, 2.5);
            EXPECT_GT(late, 10.0); // the pitch at the result's own end is another, so the instant is a claim
            // The chain's delay is a quarter of a cent at this glide, under the worst result's margin, and
            // moves every result one way, so the mean holds it: 0.10 cents at most.
            EXPECT_LT(std::fabs(row.signed_sum / pitched), 0.15);
        }
    }

    /// The frames the chain by `Factor` delays what the detector hears, at the detector's rate.
    template <std::size_t Factor>
    catenae::stage_latency delay_by() {
        const auto chain = chain_by<Factor>(detector_of<usual>(k_highest));
        return chain.template latency_before<usual>();
    }

    /// The chain's delay by `Factor` against the `frames` it is, to a hundredth of a frame, and how far it
    /// departs from that, 1.829 to 1.904 frames.
    template <std::size_t Factor>
    void check_delay(double frames) {
        const catenae::stage_latency delay = delay_by<Factor>();
        std::printf("[ measured ] the chain by %lu delays what the detector hears %.4f of its frames, within %.3f\n",
                    count(Factor), static_cast<double>(delay.nominal), static_cast<double>(delay.deviation));
        EXPECT_NEAR(static_cast<double>(delay.nominal), frames, 0.01) << "by " << Factor;
        EXPECT_LT(static_cast<double>(delay.deviation), 1.91) << "by " << Factor;
    }

    // A sine, a saw and a pulse of 15 partials gliding at 1 octave a second from 80 to 1280 Hz and back,
    // four draws of the phases each: every result within 2.5 cents of the pitch at the instant it
    // describes, and a glide's results within 0.15 cents of it on their mean, which holds the chain's
    // delay in the instant. That delay is 2.17, 2.40, 2.56, 2.77 and 2.83 of the detector's frames by 2,
    // 3, 4, 8 and 16. A board hears a sine glide from 320 to 640 Hz, once.
    // @relation(CTN-YIN-015, scope=function)
    TEST(yin_accuracy, AResultIsOfTheInstantHalfAWindowAndHalfAPeriodBack) {
        check_delay<2>(2.17);
        check_delay<3>(2.40);
        check_delay<4>(2.56);
        check_delay<8>(2.77);
        check_delay<16>(2.83);
        draws rng(15);
        if (k_emulated) {
            check_glides(wave::sine, {glide{320.0, 1.0}}, 100, 1, rng);
            return;
        }
        for (const wave kind : {wave::sine, wave::saw, wave::pulse}) {
            check_glides(kind, {glide{80.0, 1.0}, glide{1280.0, -1.0}}, 400, 4, rng);
        }
    }


    // --- A tone above the range --------------------------------------------------------------------

    /// What a result reads of a tone.
    enum class reading { none, itself, fraction, sharp, other };

    /// How `period` reads a tone of `pitch` cycles per sample: as itself within 50 cents of the tone's
    /// period, as a fraction of it within 50 cents of a whole number of its periods, 2 or more, and
    /// sharp where it is shorter than the tone's period by more than 50 cents and is no fraction.
    reading reading_of(double period, double pitch) noexcept {
        if (!(period > 0.0)) {
            return reading::none;
        }
        const double periods = period * pitch;
        const double whole   = std::floor(periods + 0.5);
        if (whole < 1.0) {
            return reading::other;
        }
        const double off = 1200.0 * std::log2(periods / whole);
        if (std::fabs(off) < k_wrong) {
            return whole > 1.5 ? reading::fraction : reading::itself;
        }
        return whole < 1.5 && off < 0.0 ? reading::sharp : reading::other;
    }

    /// The tones from `from` to `to` thousandths of a cycle per sample, and how each is read.
    struct stretch {
        int     from;
        int     to;
        reading reads;
    };

    /// What a scan of clean sines came to.
    struct scanned {
        std::size_t results   = 0;
        std::size_t unlike    = 0;      ///< read otherwise than their stretch says
        std::size_t over      = 0;      ///< at an aperiodicity not under the threshold
        std::size_t fractions = 0;      ///< read as a fraction of the tone
        std::size_t near_zero = 0;      ///< of those, at an aperiodicity under 0.01
        double      sharpest  = 0.0;    ///< cents, of those read sharp
        double      mildest   = 1200.0; ///< cents, the least of those

        /// One result of a tone at `pitch` cycles per sample, which its stretch says reads as `expected`.
        void add(const catinuum::yin_result<double>& got, double pitch, reading expected) noexcept {
            const reading reads = reading_of(got.period, pitch);
            ++results;
            unlike += reads != expected ? 1U : 0U;
            over += got.aperiodicity < 0.1 ? 0U : 1U;
            fractions += reads == reading::fraction ? 1U : 0U;
            near_zero += reads == reading::fraction && got.aperiodicity < 0.01 ? 1U : 0U;
            if (reads == reading::sharp) {
                const double off = -cents_of(1.0 / pitch, got.period);
                sharpest         = std::max(sharpest, off);
                mildest          = std::min(mildest, off);
            }
        }
    };

    /// A clean sine of level 0.1 at each thousandth of a cycle per sample of each stretch, given to the
    /// detector itself in double for 1,200 frames at four phases: the last result of each. A board hears
    /// the tone in the middle of each stretch, for 720 frames at one phase.
    scanned scan_above(double highest, const std::vector<stretch>& stretches) {
        const std::vector<double> phases =
            k_emulated ? std::vector<double>{0.1} : std::vector<double>{0.1, 0.3, 0.6, 0.85};
        const std::size_t frames = k_emulated ? 720 : 1200;
        alone<golden>     detector(detector_of<golden>(highest));
        scanned           all;
        const auto        hear = [&](int thousandths, reading expected) {
            const double pitch = static_cast<double>(thousandths) / 1000.0;
            for (const double phase : phases) {
                detector.rest();
                all.add(detector.hear(
                            frames,
                            [&](std::size_t n) { return 0.1 * turn_of(pitch * static_cast<double>(n) + phase).sine; }),
                               pitch, expected);
            }
        };
        for (const stretch& part : stretches) {
            const int first = k_emulated ? (part.from + part.to) / 2 : part.from;
            const int last  = k_emulated ? first : part.to;
            for (int k = first; k <= last; ++k) {
                hear(k, part.reads);
            }
        }
        return all;
    }

    /// A tone behind the chain, and the pitch it reads as, hertz.
    struct heard_as {
        double tone;
        double reads;
    };

    /// Clean sines behind the chain by 4 at 48 kHz, the usual detector's `highest` as given: each reads as
    /// the pitch beside it within 5 cents, at an aperiodicity under the threshold, at three phases. A
    /// board hears every `stride`-th at one phase.
    void check_high_tones(double highest, const std::vector<heard_as>& tones, std::size_t stride) {
        const std::vector<double> phases = k_emulated ? std::vector<double>{0.0} : std::vector<double>{0.0, 0.37, 0.71};
        for (std::size_t i = 0; i < tones.size(); i += k_emulated ? stride : 1) {
            double worst = 0.0;
            double read  = 0.0;
            float  depth = 0.0F;
            for (const double phase : phases) {
                behind<4>                   chain(detector_of<usual>(highest));
                catinuum::yin_result<float> got{};
                for (std::size_t h = 0; h < (k_emulated ? 8U : 12U); ++h) {
                    got = chain.hop([&](std::size_t n) {
                        return 0.1 * turn_of(tones[i].tone / 48000.0 * static_cast<double>(n) + phase).sine;
                    });
                }
                EXPECT_GT(got.period, 0.0F) << tones[i].tone;
                EXPECT_LT(got.aperiodicity, 0.1F) << tones[i].tone;
                worst = std::max(worst, std::fabs(cents_of(static_cast<double>(got.period), 12000.0 / tones[i].reads)));
                read  = 12000.0 / static_cast<double>(got.period);
                depth = got.aperiodicity;
            }
            std::printf("[ measured ] behind the chain, highest %.3f: %4.0f Hz reads as %6.1f Hz, aperiodicity %.3f\n",
                        highest, tones[i].tone, read, static_cast<double>(depth));
            EXPECT_LT(worst, 5.0) << tones[i].tone;
        }
    }

    // With `highest` at 0.175 a clean sine is read right from 0.160 to 0.221 cycles per sample, and from
    // 0.222 to 0.499 as a fraction of itself, always, at an aperiodicity under the threshold that is
    // often near 0; behind the chain 3, 4 and 5 kHz read as 1500, 2000 and 1000 Hz.
    // @relation(CTN-YIN-034, scope=function)
    TEST(yin_accuracy, AToneAboveTheRangeReadsAsAFractionOfItself) {
        const scanned all = scan_above(0.175, {{160, 221, reading::itself}, {222, 499, reading::fraction}});
        std::printf("[ measured ] highest 0.175, a clean sine from 0.160 to 0.499 cycles per sample, %lu results: %lu "
                    "read otherwise than right to 0.221 and a fraction above, %lu not under the threshold; of %lu "
                    "fractions %lu are at an aperiodicity under 0.01\n",
                    count(all.results), count(all.unlike), count(all.over), count(all.fractions), count(all.near_zero));
        EXPECT_EQ(all.results, k_emulated ? 2U : 340U * 4U);
        EXPECT_EQ(all.unlike, 0U);
        EXPECT_EQ(all.over, 0U);
        EXPECT_EQ(all.fractions, k_emulated ? 1U : 278U * 4U);
        if (!k_emulated) {
            EXPECT_GT(all.near_zero, all.fractions / 4);
        }
        check_high_tones(k_highest, {{3000.0, 1500.0}, {4000.0, 2000.0}, {5000.0, 1000.0}}, 1);
    }

    // With `highest` at 0, the type's own, a clean sine above 0.221 cycles per sample is read as itself in
    // places and as a fraction of itself in others, and from 0.462 to 0.483 as itself more than 50 cents
    // sharp, each at an aperiodicity under the threshold; behind the chain five tones read as themselves
    // and five as fractions.
    // @relation(CTN-YIN-035, scope=function)
    TEST(yin_accuracy, AHighToneWithNoHighestReadsAsItselfInPlaces) {
        const scanned all = scan_above(0.0, {{160, 221, reading::itself},
                                             {222, 226, reading::fraction},
                                             {227, 274, reading::itself},
                                             {275, 307, reading::fraction},
                                             {308, 360, reading::itself},
                                             {361, 461, reading::fraction},
                                             {462, 483, reading::sharp},
                                             {484, 499, reading::itself}});
        std::printf("[ measured ] highest 0, a clean sine from 0.160 to 0.499 cycles per sample, %lu results: %lu read "
                    "otherwise than itself to 0.221, from 0.227 to 0.274, from 0.308 to 0.360 and from 0.484, a "
                    "fraction from 0.222 to 0.226, from 0.275 to 0.307 and from 0.361 to 0.461, and itself %.1f to "
                    "%.1f cents sharp from 0.462 to 0.483; %lu not under the threshold\n",
                    count(all.results), count(all.unlike), all.mildest, all.sharpest, count(all.over));
        EXPECT_EQ(all.results, k_emulated ? 8U : 340U * 4U);
        EXPECT_EQ(all.unlike, 0U);
        EXPECT_EQ(all.over, 0U);
        EXPECT_EQ(all.fractions, k_emulated ? 3U : (5U + 33U + 101U) * 4U);
        check_high_tones(0.0,
                         {{2800.0, 2800.0},
                          {3400.0, 1700.0},
                          {3000.0, 3000.0},
                          {3600.0, 1200.0},
                          {3200.0, 3200.0},
                          {4400.0, 4400.0 / 3.0},
                          {3800.0, 3800.0},
                          {4800.0, 2400.0},
                          {4000.0, 4000.0},
                          {5000.0, 1000.0}},
                         3);
    }


    // --- A tone outside a narrowed range -----------------------------------------------------------

    /// What the tones outside one design's range came to. A range reaches a number of periods that lies
    /// from half a lag under its shortest lag to half a lag past its longest.
    struct outside {
        std::size_t above     = 0;   ///< results of tones above the range, a multiple of whose period it reaches
        std::size_t first     = 0;   ///< of those, read at the first multiple it reaches
        std::size_t none      = 0;   ///< of those, with no pitch
        std::size_t near_zero = 0;   ///< of those, with a pitch at an aperiodicity under 0.01
        std::size_t unreached = 0;   ///< results of tones above the range, of whose multiples it reaches none
        std::size_t below     = 0;   ///< results of tones below the range
        std::size_t invented  = 0;   ///< of the last two, with a pitch
        std::size_t unlike    = 0;   ///< read before the first multiple, or not under the threshold
        double      off       = 0.0; ///< the furthest a period read above the range is from a multiple, cents
        double      least     = 1.0; ///< the least aperiodicity of a result with no pitch

        /// One result of a tone of `period` frames, under a design of the lags `shortest` to `longest`.
        void add(const catinuum::yin_result<float>& got, double period, double shortest, double longest) noexcept {
            const bool   pitched = got.period > 0.0F;
            const double reached = std::ceil((shortest - 0.5) / period);
            if (!pitched) {
                least = std::min(least, static_cast<double>(got.aperiodicity));
            }
            if (period > longest || reached * period > longest + 0.5) {
                (period > longest ? below : unreached) += 1;
                invented += pitched ? 1U : 0U;
                return;
            }
            ++above;
            if (!pitched) {
                ++none;
                return;
            }
            const double read  = static_cast<double>(got.period) / period;
            const double whole = std::max(1.0, std::floor(read + 0.5));
            off                = std::max(off, std::fabs(cents_of(read, whole)));
            unlike += whole > reached - 0.5 && got.aperiodicity < 0.1F ? 0U : 1U;
            first += std::fabs(whole - reached) < 0.5 ? 1U : 0U;
            near_zero += got.aperiodicity < 0.01F ? 1U : 0U;
        }
    };

    /// Whether a tone of `period` frames is outside the lags `shortest` to `longest` and half a lag beyond
    /// them, and neither it nor a multiple of it is within a tenth of a lag of where the range's reach
    /// begins or ends, where its phase decides.
    bool clear_of(double period, double shortest, double longest) noexcept {
        const double from    = shortest - 0.5;
        const double reached = std::ceil(from / period);
        return (period < from || period > longest + 0.6) && reached * period - from > 0.1
               && from - (reached - 1.0) * period > 0.1 && std::fabs(reached * period - longest - 0.5) > 0.1;
    }

    constexpr double k_short = 4.53; ///< the shortest period at which a clean sine is read right, 1 / 0.221 frames

    /// Tones given to the detector itself under a design from `lowest` to `highest` hertz at 12 kHz, of
    /// periods 0.5 % apart from `from` frames up to `to`, the range itself left out: one result of each at
    /// two phases, after 1,200 frames. A saw or a pulse has every partial under 0.475 cycles per sample. A
    /// board hears a period in 24, for 720 frames, at one phase.
    outside hear_outside(wave kind, const std::array<double, 2>& range, double from, double to) {
        const auto design = catinuum::yin_design<float, k_longest>::from_spec(
            catinuum::yin_spec<float>{}
                .with_lowest(static_cast<float>(range[0] / 12000.0))
                .with_highest(static_cast<float>(range[1] / 12000.0)));
        outside all;
        EXPECT_TRUE(design.has_value());
        if (!design.has_value()) {
            return all;
        }
        const double              shortest = static_cast<double>(design->shortest());
        const double              longest  = static_cast<double>(design->longest());
        const std::vector<double> phases   = k_emulated ? std::vector<double>{0.1} : std::vector<double>{0.1, 0.33};
        alone<usual>              detector(usual{*design});
        for (double period = from; period < to; period *= k_emulated ? 1.127 : 1.005) {
            if (!clear_of(period, shortest, longest)) {
                continue;
            }
            const voice sound(kind, static_cast<std::size_t>(0.475 * period), nullptr);
            for (const double phase : phases) {
                detector.rest();
                const auto got = detector.hear(k_emulated ? 720 : 1200, [&](std::size_t n) {
                    return sound.at(phase + static_cast<double>(n) / period);
                });
                all.add(got, period, shortest, longest);
            }
        }
        std::printf("[ measured ] a %s of %.2f to %.2f frames outside %.0f to %.0f Hz: of %lu results above, %lu read "
                    "at the first multiple of the period in reach, %lu none, %lu at an aperiodicity under 0.01, within "
                    "%.2f cents; of %lu above with none in reach and %lu below, %lu a pitch; with none the "
                    "aperiodicity is %.3f or more\n",
                    name_of(kind), from, to, range[0], range[1], count(all.above), count(all.first), count(all.none),
                    count(all.near_zero), all.off, count(all.unreached), count(all.below), count(all.invented),
                    all.least);
        return all;
    }

    // Under a design for 80 to 1000, 200 to 400 or 100 to 120 Hz at 12 kHz, at a threshold of 0.1, a clean
    // sine above the range of a period of 4.53 frames or more is read at the first whole number of its
    // periods the range reaches, most at an aperiodicity under 0.01, and where it reaches none has no
    // pitch, at 1.000. A shorter sine, and a saw or a pulse with partials to near the detector's Nyquist,
    // is read at the first such number or a later one, or has no pitch. Below the range, to twice its
    // longest lag, none has a pitch; under a design for 40 to 1000 Hz some pulses there have one. A tone
    // within a tenth of a lag of where a range's reach begins or ends is left out: its phase decides.
    // Behind the chain, under a highest of 1000 Hz, 1050, 1200, 2000 and 2400 Hz read as 525, 600, 1000
    // and 800 Hz.
    // @relation(CTN-YIN-045, scope=function)
    TEST(yin_accuracy, AToneAboveANarrowedRangeIsNotRejected) {
        constexpr std::array<std::array<double, 2>, 3> ranges{{{{80.0, 1000.0}}, {{200.0, 400.0}}, {{100.0, 120.0}}}};
        for (const std::array<double, 2>& range : ranges) {
            const double twice = 24000.0 / range[0]; // twice the longest lag
            for (const wave kind : {wave::sine, wave::saw, wave::pulse}) {
                const outside all = hear_outside(kind, range, k_short, twice);
                EXPECT_GT(all.above, 0U) << name_of(kind) << " above " << range[1];
                EXPECT_GT(all.below, 0U) << name_of(kind) << " below " << range[0];
                EXPECT_EQ(all.unlike, 0U) << name_of(kind) << " above " << range[1];
                EXPECT_EQ(all.invented, 0U) << name_of(kind) << " outside " << range[0] << " to " << range[1];
                EXPECT_LT(all.none * 2, all.above) << name_of(kind) << " above " << range[1];
                EXPECT_LT(all.off, kind == wave::sine ? 1.0 : 25.0) << name_of(kind) << " above " << range[1];
                if (kind == wave::sine) {
                    EXPECT_EQ(all.first, all.above) << "a sine above " << range[1];
                    EXPECT_GT(all.near_zero * 2, all.above) << "a sine above " << range[1];
                    EXPECT_GT(all.least, 0.9995) << "a sine outside " << range[0] << " to " << range[1];
                }
            }
            const outside high = hear_outside(wave::sine, range, 2.004, k_short);
            EXPECT_EQ(high.unlike, 0U) << "a high sine above " << range[1];
            EXPECT_LT(high.none * 2, high.above) << "a high sine above " << range[1];
            EXPECT_LT(high.off, 25.0) << "a high sine above " << range[1];
            if (!k_emulated) {
                EXPECT_LT(high.first, high.above) << "a high sine above " << range[1];
            }
        }
        if (!k_emulated) {
            EXPECT_GT(hear_outside(wave::pulse, {{40.0, 1000.0}}, 300.0, 600.0).invented, 0U);
        }
        check_high_tones(1000.0 / 12000.0, {{1050.0, 525.0}, {1200.0, 600.0}, {2000.0, 1000.0}, {2400.0, 800.0}}, 1);
    }


    // --- A tone below the range --------------------------------------------------------------------

    /// What a low tone's results came to, from the seventh on.
    struct low_tone {
        std::size_t results = 0;
        std::size_t pitched = 0;
        std::size_t under   = 0;   ///< with an aperiodicity under 0.9995
        double      least   = 1.0; ///< the least aperiodicity
        double      worst   = 0.0; ///< cents, of those with a pitch
    };

    /// A sound at `hz` behind the chain by 4 at 48 kHz, its partials in phase or at phases drawn. A board
    /// hears 12 hops of a sound of 64 partials at most, and elsewhere 30 of every partial to 20 kHz.
    low_tone hear_low(wave kind, double hz, bool drawn) {
        draws             rng(36);
        const std::size_t partials =
            k_emulated ? std::min<std::size_t>(partials_of(hz, 48000.0), 64) : partials_of(hz, 48000.0);
        const voice sound(kind, partials, drawn ? &rng : nullptr);
        behind<4>   chain(detector_of<usual>(k_highest));
        low_tone    all;
        for (std::size_t h = 0; h < (k_emulated ? 12U : 30U); ++h) {
            const auto got = chain.hop([&](std::size_t n) { return sound.at(hz / 48000.0 * static_cast<double>(n)); });
            if (h < k_settling) {
                continue;
            }
            ++all.results;
            all.least = std::min(all.least, static_cast<double>(got.aperiodicity));
            all.under += static_cast<double>(got.aperiodicity) < 0.9995 ? 1U : 0U;
            if (got.period > 0.0F) {
                ++all.pitched;
                all.worst = std::max(all.worst, std::fabs(cents_of(static_cast<double>(got.period), 12000.0 / hz)));
            }
        }
        return all;
    }

    constexpr double k_lowest = 12000.0 / static_cast<double>(k_longest); ///< the type's lowest pitch, 40 Hz

    /// The tones under the lowest pitch, hertz: the first has a period of one lag more than the longest,
    /// 39.87 Hz. A board hears that one and the last.
    std::vector<double> low_tones() {
        const double past = 12000.0 / static_cast<double>(k_longest + 1);
        if (k_emulated) {
            return {past, 20.0};
        }
        return {past, 39.0, 36.0, 30.0, 20.0};
    }

    // A sine or a saw behind the chain by 4 at 48 kHz, under the 40 Hz the type goes down to, at 39, 36, 30
    // or 20 Hz or at the pitch whose period is 301 of the detector's frames, one lag past the longest: no
    // result has a pitch, and the aperiodicity is 1.000 in phase; with a saw's phases drawn a window of
    // the 30 Hz saw's is 0.980, three times in 24 results since the sound comes again every ten hops, a
    // dip of d' that is no dip under the threshold. At 40 Hz itself, a period of the longest
    // lag, the same tones read their pitch. A board hears the tone of 301 frames and 20 Hz, in phase.
    // @relation(CTN-YIN-036, scope=function)
    TEST(yin_accuracy, AToneBelowTheLowestHasNoPitch) {
        for (const wave kind : {wave::sine, wave::saw}) {
            for (const double hz : low_tones()) {
                const low_tone plain = hear_low(kind, hz, false);
                std::printf("[ measured ] a %s at %.2f Hz behind the chain, in phase: %lu of %lu results with a pitch, "
                            "the least aperiodicity %.3f\n",
                            name_of(kind), hz, count(plain.pitched), count(plain.results), plain.least);
                EXPECT_EQ(plain.pitched, 0U) << name_of(kind) << " at " << hz;
                EXPECT_GT(plain.least, 0.9995) << name_of(kind) << " at " << hz;
                if (!k_emulated) {
                    const low_tone drawn = hear_low(kind, hz, true);
                    std::printf("[ measured ] a %s at %.2f Hz behind the chain, its phases drawn: %lu of %lu results "
                                "with a pitch, the least aperiodicity %.3f, %lu under 1.000\n",
                                name_of(kind), hz, count(drawn.pitched), count(drawn.results), drawn.least,
                                count(drawn.under));
                    EXPECT_EQ(drawn.pitched, 0U) << name_of(kind) << " at " << hz;
                    EXPECT_GT(drawn.least, 0.95) << name_of(kind) << " at " << hz;
                }
            }
            const low_tone inside = hear_low(kind, k_lowest, false);
            std::printf("[ measured ] a %s at %.2f Hz behind the chain, the lowest pitch: %lu of %lu results with a "
                        "pitch, within %.2f cents\n",
                        name_of(kind), k_lowest, count(inside.pitched), count(inside.results), inside.worst);
            EXPECT_EQ(inside.pitched, inside.results);
            EXPECT_LT(inside.worst, 1.0);
        }
    }


    // --- A tone far under a constant, and a tone alone far under 1 ---------------------------------

    constexpr double k_tenth_db = 0.98855309465693884; ///< 0.1 dB down: 10^(-1 / 200)

    /// The periods a level is swept at, frames: three of them on a board.
    std::vector<double> swept_periods() {
        if (k_emulated) {
            return {5.8, 77.3, 290.0};
        }
        return {5.8, 6.3, 6.622, 9.954, 12.5, 27.3, 40.6, 77.3, 120.4, 225.236, 290.0};
    }

    /// Whether `value` is 1.
    bool is_one(float value) noexcept {
        return !(value < 1.0F) && !(value > 1.0F);
    }

    /// What a sweep of a sine's level came to, over every period.
    struct swept {
        std::size_t results    = 0;
        std::size_t wrong      = 0;      ///< with a pitch more than 50 cents from the tone's
        std::size_t not_silent = 0;      ///< with no pitch and an aperiodicity that is not 1
        double      first_none = 1000.0; ///< the least dB down at which a period had none
        double      last_read  = 0.0;    ///< the most dB down at which a period was read
        double      worst      = 0.0;    ///< cents, of those read
    };

    /// A sine at each of the swept periods and at each of `steps` tenths of a dB under `top_db`, as
    /// `constant + scale * level * sine`, 720 frames given to the usual detector itself from rest: the
    /// result those complete. The levels are `top` times a constant step, so each is the same bits
    /// whichever are run.
    swept sweep_levels(double constant, double scale, double top, double top_db,
                       const std::vector<std::size_t>& steps) {
        alone<usual> detector(detector_of<usual>(k_highest));
        swept        all;
        for (const double period : swept_periods()) {
            double      level = top;
            std::size_t at    = 0;
            for (const std::size_t step : steps) {
                for (; at < step; ++at) {
                    level *= k_tenth_db;
                }
                detector.rest();
                const auto   got = detector.hear(720, [&](std::size_t n) {
                    return constant + scale * level * turn_of(static_cast<double>(n) / period).sine;
                });
                const double db  = top_db + static_cast<double>(step) / 10.0;
                ++all.results;
                if (got.period > 0.0F) {
                    const double off = std::fabs(cents_of(static_cast<double>(got.period), period));
                    all.wrong += off > k_wrong ? 1U : 0U;
                    all.worst     = std::max(all.worst, off);
                    all.last_read = std::max(all.last_read, db);
                }
                else {
                    all.not_silent += is_one(got.aperiodicity) ? 0U : 1U;
                    all.first_none = std::min(all.first_none, db);
                }
            }
        }
        return all;
    }

    /// Every tenth of a dB from 0 to `last` tenths down; on a board, `few` alone.
    std::vector<std::size_t> steps_to(std::size_t last, const std::vector<std::size_t>& few) {
        if (k_emulated) {
            return few;
        }
        std::vector<std::size_t> every(last + 1);
        for (std::size_t i = 0; i <= last; ++i) {
            every[i] = i;
        }
        return every;
    }

    // A sine 100 to 130 dB under a constant of 0.3, by 0.1 dB at 11 periods: read as itself to 120.0 dB
    // under at every period, none from 120.5 at every period, and never read as another pitch. A board
    // hears three periods at 100, 120, 120.5 and 130 dB under.
    // @relation(CTN-YIN-041, scope=function)
    TEST(yin_accuracy, AToneFarUnderAConstantHasNoPitch) {
        const swept all = sweep_levels(0.3, 0.3, 1e-5, 100.0, steps_to(300, {0, 200, 205, 300}));
        std::printf("[ measured ] a sine under a constant, %lu results: the least level with no pitch at any period "
                    "%.1f dB under, the deepest read at any %.1f dB under, within %.2f cents where read, %lu read as "
                    "another pitch\n",
                    count(all.results), all.first_none, all.last_read, all.worst, count(all.wrong));
        EXPECT_EQ(all.results, swept_periods().size() * (k_emulated ? 4U : 301U));
        EXPECT_GT(all.first_none, 120.0);
        EXPECT_LT(all.last_read, 120.5);
        EXPECT_EQ(all.wrong, 0U);
        EXPECT_EQ(all.not_silent, 0U);
    }

    /// A tone at 1 kHz on a constant of 0.3: `from_db` dB against the constant for `hold` seconds, then
    /// fading at 60 dB a second for `fade` more.
    struct fading {
        double from_db;
        double hold;
        double fade;
    };

    /// What the results of a fade came to, from the fade's start on.
    struct faded {
        std::size_t own   = 0; ///< within 50 cents of the tone
        std::size_t other = 0; ///< at another pitch
        std::size_t none  = 0;
        std::size_t back  = 0;   ///< with a pitch after one with none
        double      last  = 0.0; ///< dB under the constant where the last result with a pitch ended
        bool        ends_with_none{};
    };

    /// The fade behind the chain by `Factor` at `rate`.
    template <std::size_t Factor>
    faded hear_fade(double rate, const fading& how) {
        behind<Factor>    chain(detector_of<usual>(k_highest));
        const double      step  = std::pow(10.0, -60.0 / 20.0 / rate); // a frame of the fade
        const double      per   = static_cast<double>(Factor * k_hop) / rate;
        const std::size_t hops  = static_cast<std::size_t>((how.hold + how.fade) / per);
        const std::size_t first = static_cast<std::size_t>(how.hold / per);
        double            gain  = std::pow(10.0, how.from_db / 20.0);
        faded             all;
        for (std::size_t h = 0; h < hops; ++h) {
            const auto got = chain.hop([&](std::size_t n) {
                const double t = static_cast<double>(n) / rate;
                gain *= t > how.hold ? step : 1.0;
                return 0.3 + 0.3 * gain * turn_of(1000.0 * t).sine;
            });
            if (h < first) {
                continue;
            }
            all.ends_with_none = !(got.period > 0.0F);
            if (all.ends_with_none) {
                ++all.none;
                continue;
            }
            const bool own =
                std::fabs(cents_of(static_cast<double>(got.period), rate / static_cast<double>(Factor) / 1000.0))
                < k_wrong;
            all.own += own ? 1U : 0U;
            all.other += own ? 0U : 1U;
            all.back += all.none > 0 ? 1U : 0U;
            all.last = -20.0 * std::log10(gain);
        }
        std::printf("[ measured ] a tone fading under a constant behind the chain by %lu at %.0f Hz: %lu results at "
                    "its own pitch, %lu at another, %lu with none, %lu with a pitch after one with none; the last "
                    "pitch %.1f dB under\n",
                    count(Factor), rate, count(all.own), count(all.other), count(all.none), count(all.back), all.last);
        return all;
    }

    /// A fade goes from the tone's own pitch to none, by way of no other, and does not come back.
    void check_fade(const faded& all) {
        EXPECT_GT(all.own, 10U);
        EXPECT_GT(all.none, 10U);
        EXPECT_EQ(all.other, 0U);
        EXPECT_EQ(all.back, 0U);
        EXPECT_TRUE(all.ends_with_none);
        EXPECT_GT(all.last, 119.0);
        EXPECT_LT(all.last, 123.0);
    }

    // A 1 kHz tone on a constant fading from 80 to 140 dB under it behind the chain, at every factor: its
    // own pitch, then none, and no other pitch between. A board hears the fade from 112 dB under, by 4.
    // @relation(CTN-YIN-041, scope=function)
    TEST(yin_accuracy, AToneFadingUnderAConstantGoesFromItsPitchToNone) {
        if constexpr (k_emulated) {
            check_fade(hear_fade<4>(48000.0, {-112.0, 0.1, 0.3}));
        }
        else {
            const fading how{-80.0, 0.5, 1.0};
            check_fade(hear_fade<2>(24000.0, how));
            check_fade(hear_fade<3>(32000.0, how));
            check_fade(hear_fade<4>(48000.0, how));
            check_fade(hear_fade<8>(96000.0, how));
            check_fade(hear_fade<16>(192000.0, how));
        }
    }


    // --- The period against a dense search ---------------------------------------------------------

    using curve = std::array<double, k_lags + 1>; ///< a difference function, by lag

    /// The difference function of the last `k_window` of `heard`'s frames by its definition, in double:
    /// at each lag the sum of the squares of a frame less the frame that lag before it, a frame before the
    /// first being 0.
    curve difference_of(const std::vector<double>& heard) {
        curve      d{};
        const auto end  = static_cast<std::ptrdiff_t>(heard.size());
        const auto at   = [&](std::ptrdiff_t j) { return j >= 0 ? heard[static_cast<std::size_t>(j)] : 0.0; };
        const auto lags = static_cast<std::ptrdiff_t>(k_lags);
        for (std::ptrdiff_t k = 1; k <= lags; ++k) {
            double sum = 0.0;
            for (std::ptrdiff_t j = end - static_cast<std::ptrdiff_t>(k_window); j < end; ++j) {
                const double off = at(j) - at(j - k);
                sum += off * off;
            }
            d[static_cast<std::size_t>(k)] = sum;
        }
        return d;
    }

    /// The least value of the parabola through a, b and c a lag apart, b where they do not bend upward:
    /// a dip's depth, held at 0 or more.
    double depth_of(double a, double b, double c) noexcept {
        const double bend = a - 2.0 * b + c;
        if (!(bend > 0.0)) {
            return std::max(b, 0.0);
        }
        const double place = std::min(0.5, std::max(-0.5, (a - c) / (2.0 * bend)));
        return std::max(b - (a - c) * place / 4.0, 0.0);
    }

    /// The lag of the dip the detector's rule takes in `d`, 0 with none: the first of the lags from
    /// `shortest` to `longest` at which d' is under 1, not above its value a lag before and under its value
    /// a lag after, and whose depth is under 0.1.
    std::size_t dip_of(const curve& d, std::size_t shortest, std::size_t longest) noexcept {
        std::array<double, k_lags + 1> normalized{};
        double                         sum = 0.0;
        normalized[0]                      = 1.0;
        for (std::size_t k = 1; k <= longest + 1; ++k) {
            sum += d[k];
            normalized[k] = sum > 0.0 ? d[k] * static_cast<double>(k) / sum : 1.0;
        }
        for (std::size_t k = shortest; k <= longest; ++k) {
            const double here = normalized[k];
            if (here < 1.0 && here <= normalized[k - 1] && here < normalized[k + 1]
                && depth_of(normalized[k - 1], here, normalized[k + 1]) < 0.1) {
                return k;
            }
        }
        return 0;
    }

    /// The weight of a lag `u` lags from a read whose nearest whole lag on that side is `near` lags from
    /// it: a sinc under a raised cosine that falls to 0 eight lags past that one.
    double weight_of(double u, double near) noexcept {
        const double pi   = k_two_pi / 2.0;
        const double sinc = u > 0.0 ? std::sin(pi * u) / (pi * u) : 1.0;
        return sinc * (0.5 + 0.5 * std::cos(pi * u / (near + 8.0)));
    }

    /// The read of `d` at `lag`, between whole lags: the 8 lags on each side by their weights, over the
    /// weights' sum, a lag below 0 read as its mirror.
    double read_of(const curve& d, double lag) noexcept {
        const auto   left   = static_cast<std::ptrdiff_t>(lag);
        const double phi    = lag - static_cast<double>(left);
        double       sum    = 0.0;
        double       weight = 0.0;
        for (std::ptrdiff_t n = 0; n < 8; ++n) {
            const double before = weight_of(phi + static_cast<double>(n), phi);
            const double after  = weight_of(1.0 - phi + static_cast<double>(n), 1.0 - phi);
            sum += before * d[static_cast<std::size_t>(std::abs(left - n))];
            sum += after * d[static_cast<std::size_t>(left + 1 + n)];
            weight += before + after;
        }
        return sum / weight;
    }

    /// Where the read of `d` is least within a lag of the whole lag `from`: on a grid of a 64th of a lag,
    /// then by golden section between the grid's points either side of its least.
    double least_near(const curve& d, std::size_t from) noexcept {
        double best  = static_cast<double>(from);
        double least = read_of(d, best);
        for (int i = -63; i <= 63; ++i) {
            const double at   = static_cast<double>(from) + static_cast<double>(i) / 64.0;
            const double here = read_of(d, at);
            if (here < least) {
                least = here;
                best  = at;
            }
        }
        const double golden_ratio = 0.6180339887498949;
        double       lo           = best - 1.0 / 64.0;
        double       hi           = best + 1.0 / 64.0;
        for (int i = 0; i < 32; ++i) {
            const double p = hi - golden_ratio * (hi - lo);
            const double q = lo + golden_ratio * (hi - lo);
            if (read_of(d, p) < read_of(d, q)) {
                hi = q;
            }
            else {
                lo = p;
            }
        }
        return (lo + hi) / 2.0;
    }

    /// Where a dense search puts the period of the window that ends `heard`, 0 with no dip: from the dip
    /// the detector's rule takes, d's own minimum at that lag or a longer one, and the read's least within
    /// a lag of it.
    double dense_period(const std::vector<double>& heard) {
        const curve d   = difference_of(heard);
        std::size_t dip = dip_of(d, 5, k_longest);
        if (dip == 0) {
            return 0.0;
        }
        while (dip < k_longest && d[dip + 1] < d[dip]) {
            ++dip;
        }
        return least_near(d, dip);
    }

    /// How far the detector's periods lie from the dense search's.
    struct apart {
        std::size_t results  = 0;
        std::size_t pitched  = 0;   ///< with a pitch by both
        std::size_t parted   = 0;   ///< with a pitch by one and none by the other
        std::size_t far      = 0;   ///< over 1e-2 frames apart
        double      farthest = 0.0; ///< frames, of those
        double      by_whole = 0.0; ///< frames, the most of the rest within a tenth of a whole lag
        double      between  = 0.0; ///< frames, the most of the rest elsewhere

        void add(double period, double dense) noexcept {
            ++results;
            if ((period > 0.0) != (dense > 0.0)) {
                ++parted;
                return;
            }
            if (!(period > 0.0)) {
                return;
            }
            ++pitched;
            const double off = std::fabs(period - dense);
            if (off > 1e-2) {
                ++far;
                farthest = std::max(farthest, off);
            }
            else if (std::fabs(dense - std::floor(dense + 0.5)) < 0.1) {
                by_whole = std::max(by_whole, off);
            }
            else {
                between = std::max(between, off);
            }
        }

        /// The most of those not far apart.
        double most() const noexcept {
            return std::max(by_whole, between);
        }
    };

    /// A tone behind the chain by 4 for 10 hops from rest: the usual detector's period in the tap, and
    /// the same detector's in double given what the tap was given, each against the dense search of those
    /// frames, from result `from` on.
    void hear_against_dense(const std::vector<float>& tone, std::size_t from, apart& in_float, apart& in_double) {
        behind<4>           chain(detector_of<usual>(k_highest));
        alone<golden>       same(detector_of<golden>(k_highest));
        std::vector<double> heard;
        for (std::size_t h = 0; h < 10; ++h) {
            const auto got = chain.hop([&](std::size_t n) { return tone[n]; });
            for (const float frame : chain.heard()) {
                heard.push_back(static_cast<double>(frame));
            }
            const auto gold = same.hear(k_hop, [&](std::size_t n) { return heard[n]; });
            if (h >= from) {
                const double dense = dense_period(heard);
                in_float.add(static_cast<double>(got.period), dense);
                in_double.add(gold.period, dense);
            }
        }
    }

    /// 10 hops of a sound at `hz`, as the chain by 4 at 48 kHz is given them.
    std::vector<float> steady_tone(const voice& sound, double hz) {
        std::vector<float> tone(10 * 4 * k_hop);
        for (std::size_t n = 0; n < tone.size(); ++n) {
            tone[n] = static_cast<float>(sound.at(hz / 48000.0 * static_cast<double>(n)));
        }
        return tone;
    }

#if !defined(CATENAE_TEST_EMULATED) // 2,320 results, each against a search of its own window in double

    /// Tones over the three bands, and tones whose periods lie within 0.02 of a whole lag, each clean
    /// and with noise 20 dB under, every result from rest on.
    void dense_tones(draws& rng, apart& in_float, apart& in_double) {
        const auto both = [&](const voice& sound, double hz) {
            const std::vector<float> tone = steady_tone(sound, hz);
            hear_against_dense(tone, 0, in_float, in_double);
            hear_against_dense(with_noise(tone, rng), 0, in_float, in_double);
        };
        for (const wave kind : {wave::sine, wave::saw, wave::pulse}) {
            for (const auto& band : k_bands) {
                for (std::size_t i = 0; i < 4; ++i) {
                    const double hz =
                        band[0] * std::pow(band[1] / band[0], (static_cast<double>(i) + rng.unit()) / 4.0);
                    both(voice(kind, partials_of(hz, 48000.0), &rng), hz);
                }
            }
        }
        for (std::size_t i = 0; i < 40; ++i) {
            const double lag = 6.0 + std::floor(rng.unit() * 293.0) + 0.04 * rng.unit() - 0.02;
            for (const wave kind : {wave::sine, wave::pulse}) {
                both(voice(kind, partials_of(12000.0 / lag, 48000.0), &rng), 12000.0 / lag);
            }
        }
    }

#else

    /// A sine whose period is within 0.02 of a whole lag, clean, and a saw between two with noise 20 dB
    /// under, the last two results of each.
    void dense_tones(draws& rng, apart& in_float, apart& in_double) {
        hear_against_dense(steady_tone(voice(wave::sine, 1, &rng), 12000.0 / 100.01), 8, in_float, in_double);
        const std::vector<float> saw = steady_tone(voice(wave::saw, 20, &rng), 12000.0 / 37.6);
        hear_against_dense(with_noise(saw, rng), 8, in_float, in_double);
    }

#endif // CATENAE_TEST_EMULATED

    // Steady tones behind the chain, clean and with noise 20 dB under: the period is under 1e-2 frames
    // from where a dense search of the same read is least, in float and in double, the two never part on
    // whether there is a pitch, and the most of the distance is by a whole lag. A board hears two tones.
    // @relation(CTN-YIN-042, scope=function)
    TEST(yin_accuracy, ThePeriodIsWhereADenseSearchPutsItBehindTheChain) {
        apart in_float;
        apart in_double;
        draws rng(42);
        dense_tones(rng, in_float, in_double);
        std::printf("[ measured ] the period from a dense search behind the chain, %lu results, %lu with a pitch: in "
                    "float %.1e frames at most, in double %.1e within a tenth of a whole lag and %.1e elsewhere; %lu "
                    "and %lu over 1e-2 frames apart, %lu and %lu parted\n",
                    count(in_float.results), count(in_float.pitched), in_float.most(), in_double.by_whole,
                    in_double.between, count(in_float.far), count(in_double.far), count(in_float.parted),
                    count(in_double.parted));
        EXPECT_EQ(in_float.results, k_emulated ? 4U : 2320U);
        EXPECT_GT(in_float.pitched, in_float.results / 2);
        EXPECT_EQ(in_float.parted + in_double.parted, 0U);
        EXPECT_EQ(in_float.far + in_double.far, 0U);
        if (!k_emulated) {
            EXPECT_LT(in_double.between, 1e-3);
            EXPECT_GT(in_double.by_whole, in_double.between);
        }
    }

#if !defined(CATENAE_TEST_EMULATED) // 1,200 results in double, each against a search of its own window

    // A sine with white noise 20 dB under it over the detector's whole band, given to the detector
    // itself in double, 120 draws of a period from 5 to 299 frames, every result from rest on: one result
    // lies about a frame from the dense search, and every other under 1e-2 frames. There the read has two
    // lows within a lag of each other, and the detector's halving takes one and the search the other.
    // @relation(CTN-YIN-042, scope=function)
    TEST(yin_accuracy, AloneInNoiseThePeriodCanLieAFrameFromTheDenseSearch) {
        apart all;
        for (std::size_t seed = 1; seed <= 120; ++seed) {
            draws               rng(1000 + seed);
            const double        period = 5.0 + 294.0 * rng.unit();
            const double        phase  = rng.unit();
            const double        scale  = std::sqrt(3.0 * 0.005 / 100.0); // uniform draws 20 dB under a sine of 0.1
            std::vector<double> tone(10 * k_hop);
            for (std::size_t n = 0; n < tone.size(); ++n) {
                tone[n] = 0.1 * turn_of(static_cast<double>(n) / period + phase).sine + scale * rng.centred();
            }
            alone<golden>       detector(detector_of<golden>(k_highest));
            std::vector<double> heard;
            for (std::size_t h = 0; h < 10; ++h) {
                heard.insert(heard.end(), tone.begin() + static_cast<std::ptrdiff_t>(h * k_hop),
                             tone.begin() + static_cast<std::ptrdiff_t>((h + 1) * k_hop));
                const auto got = detector.hear(k_hop, [&](std::size_t n) { return tone[n]; });
                all.add(got.period, dense_period(heard));
            }
        }
        std::printf("[ measured ] the period from a dense search, a sine in noise given to the detector itself, %lu "
                    "results, %lu with a pitch: %lu over 1e-2 frames apart, %.2f frames at most, the rest within "
                    "%.1e; %lu parted\n",
                    count(all.results), count(all.pitched), count(all.far), all.farthest, all.most(),
                    count(all.parted));
        EXPECT_EQ(all.results, 1200U);
        EXPECT_EQ(all.parted, 0U);
        EXPECT_GE(all.far, 1U);
        EXPECT_LE(all.far, 3U);
        EXPECT_GT(all.farthest, 0.5);
        EXPECT_LT(all.farthest, 1.5);
    }

#endif // CATENAE_TEST_EMULATED


    // --- The levels float reads --------------------------------------------------------------------

    /// Whether this thread's float arithmetic gives 0 for a result under the smallest normal value.
    bool flushes() noexcept {
        volatile float least = std::numeric_limits<float>::min();
        volatile float half  = 0.5F;
        const float    under = least * half;
        return !(under > 0.0F);
    }

    /// 10 to the power `decade`, by products alone.
    double decade_of(int decade) noexcept {
        double level = 1.0;
        for (int i = 0; i < std::abs(decade); ++i) {
            level *= 10.0;
        }
        return decade < 0 ? 1.0 / level : level;
    }

    /// A saw of period 77.3 frames, its partials to 0.45 of the rate and in phase, at `level`: 720 frames
    /// given to the usual detector itself from rest.
    catinuum::yin_result<float> hear_saw_at(double level) {
        alone<usual> detector(detector_of<usual>(k_highest));
        const voice  saw(wave::saw, 34, nullptr, level);
        return detector.hear(720, [&](std::size_t n) { return saw.at(static_cast<double>(n) / 77.3); });
    }

    /// The decades from 1e-18 to 1e16 at which the saw is read within 0.01 frames of its period, of 35; a
    /// board hears five of them. And whether it has none a decade under, at 5e16, where each lag's sum is
    /// finite and their total is not, and a decade over.
    void check_decades() {
        const std::vector<int> few  = {-18, -9, 0, 8, 16};
        std::size_t            read = 0;
        std::size_t            all  = 0;
        for (int decade = -18; decade <= 16; ++decade) {
            if (k_emulated && std::find(few.begin(), few.end(), decade) == few.end()) {
                continue;
            }
            const auto got = hear_saw_at(decade_of(decade));
            ++all;
            read += std::fabs(static_cast<double>(got.period) - 77.3) < 0.01 ? 1U : 0U;
        }
        std::size_t none = 0;
        for (const double level : {decade_of(-19), 5.0 * decade_of(16), decade_of(17)}) {
            const auto got = hear_saw_at(level);
            none += !(got.period > 0.0F) && is_one(got.aperiodicity) ? 1U : 0U;
        }
        std::printf("[ measured ] a saw's level, subnormals %s: read right at %lu of %lu decades from 1e-18 to 1e16, "
                    "and no pitch at an aperiodicity of 1 at %lu of 3 levels outside, 1e-19, 5e16 and 1e17\n",
                    flushes() ? "flushed" : "kept", count(read), count(all), count(none));
        EXPECT_EQ(read, all);
        EXPECT_EQ(none, 3U);
    }

    // A saw at each decade of level from 1e-18 to 1e16 is read right by the float detector, whether the
    // thread flushes subnormals or keeps them; a decade under it has no pitch, its sums under the floor,
    // and none at 5e16 and a decade over, the sums' total not finite. Where the target has no such setting
    // both runs are the target's.
    // @relation(CTN-YIN-043, scope=function)
    TEST(yin_accuracy, FloatReadsATonesLevelFrom1eMinus18To1e16) {
        for (const bool flush : {true, false}) {
            const catenae_test::flush_to_zero_scope scope(flush);
            check_decades();
        }
    }

    // A sine alone 350 to 365 dB under 1, by 0.1 dB at 11 periods: read to 357.8 dB under at every period
    // and none from 358.3, whichever the thread does with subnormals, and near there read up to some 20
    // cents out where they are flushed and within a cent where they are kept. A board hears three periods
    // at 350, 357.8, 358.3 and 365 dB under.
    // @relation(CTN-YIN-043, scope=function)
    TEST(yin_accuracy, ASineAloneIsReadTo358dBUnderFullScale) {
        for (const bool flush : {true, false}) {
            const catenae_test::flush_to_zero_scope scope(flush);
            const bool                              flushed = flushes();
            // 1e-17 times the root of a tenth is 350 dB under 1.
            const swept all =
                sweep_levels(0.0, 1.0, 1e-17 * 0.31622776601683794, 350.0, steps_to(150, {0, 78, 83, 150}));
            std::printf("[ measured ] a sine alone, subnormals %s, %lu results: the least level with no pitch at any "
                        "period %.1f dB under 1, the deepest read at any %.1f dB under, within %.2f cents where read, "
                        "%lu read as another pitch\n",
                        flushed ? "flushed" : "kept", count(all.results), all.first_none, all.last_read, all.worst,
                        count(all.wrong));
            EXPECT_EQ(all.results, swept_periods().size() * (k_emulated ? 4U : 151U));
            EXPECT_GT(all.first_none, 357.8);
            EXPECT_LT(all.last_read, 358.3);
            EXPECT_EQ(all.wrong, 0U);
            EXPECT_EQ(all.not_silent, 0U);
            EXPECT_LT(all.worst, flushed ? 25.0 : 1.0);
            if (flushed && !k_emulated) {
                EXPECT_GT(all.worst, 10.0);
            }
        }
    }

    /// What the detector and a meter beside it say of the saw at `level`: the detector's result, and the
    /// meter's reading of the same 360 frames, dB over full scale.
    struct beside {
        catinuum::yin_result<float> pitch;
        double                      dbfs;
    };

    /// The saw at `level` through a chain of the two taps, the meter's hop and window the detector's.
    beside hear_beside(double level) {
        using meter_type = catenae::rms_meter<float, 1, k_hop, k_window>;
        const auto chain = catenae::tap{meter_type{}} | catenae::tap{detector_of<usual>(k_highest)};
        using chain_type = decltype(chain);
        const voice saw(wave::saw, 34, nullptr, level);
        auto        memory = std::make_unique<catenae::memory_of<chain_type>>();
        chain.reset(memory->state);
        std::array<float, k_hop> in{};
        std::array<float, k_hop> out{};
        for (std::size_t h = 0; h < 6; ++h) {
            for (std::size_t i = 0; i < k_hop; ++i) {
                in[i] = static_cast<float>(saw.at(static_cast<double>(h * k_hop + i) / 77.3));
            }
            EXPECT_EQ(chain.process(memory->state, memory->workspace, span<const float>(in), span<float>(out)), k_hop);
        }
        const auto& meter    = catenae::stage<meter_type>(chain);
        const auto& detector = catenae::stage<usual>(chain);
        const float energy   = meter.result(chain_type::stage_state<meter_type>(memory->state))[0];
        return {detector.result(chain_type::stage_state<usual>(memory->state))[0],
                static_cast<double>(meter_type::dbfs(energy))};
    }

    // An `rms_meter` in a tap beside the detector shows the level: where the detector has no pitch for a
    // saw at 1e17, the meter reads some 339 dB over full scale, and for one at 1e-19 under 360 dB below
    // it; at a level of 1 the detector reads the saw and the meter reads its level.
    // @relation(CTN-YIN-043, scope=function)
    TEST(yin_accuracy, AMeterBesideTheDetectorShowsTheLevel) {
        const beside loud  = hear_beside(decade_of(17));
        const beside plain = hear_beside(1.0);
        const beside quiet = hear_beside(decade_of(-19));
        std::printf("[ measured ] a meter beside the detector: a saw at 1e17 reads a period of %.1f at %.1f dB, at 1 "
                    "%.3f at %.1f dB, at 1e-19 %.1f at %.1f dB\n",
                    static_cast<double>(loud.pitch.period), loud.dbfs, static_cast<double>(plain.pitch.period),
                    plain.dbfs, static_cast<double>(quiet.pitch.period), quiet.dbfs);
        EXPECT_FALSE(loud.pitch.period > 0.0F);
        EXPECT_GT(loud.dbfs, 330.0);
        EXPECT_LT(loud.dbfs, 345.0);
        EXPECT_NEAR(static_cast<double>(plain.pitch.period), 77.3, 0.01);
        EXPECT_NEAR(plain.dbfs, -1.0, 1.0);
        EXPECT_FALSE(quiet.pitch.period > 0.0F);
        EXPECT_LT(quiet.dbfs, -360.0);
    }

} // namespace
