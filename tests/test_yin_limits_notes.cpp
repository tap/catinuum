/// @file test_yin_limits_notes.cpp
/// @brief The pitch detector's limits of notes that change, move and end (include/catinuum/yin.h's
/// card): a change of note, which can read the notes' common fundamental, a pitch between them or
/// another; a note's end; the ring of the chain by 3; a vibrato on a pulse; a fast glide; and what the
/// chain by 3 takes away.
//
// Copyright 2026 Timothy Place
//
// Each test runs a reduced set of the signals its limit was measured on, and holds the limit to be
// there and of about that size: the larger run's figures are the requirement's. Every signal is a sum
// of sines made here from series of this file's own, with no function of the maths library whose last
// bit a platform could round another way, so the frames are the same bits wherever the battery runs.
// The bounds still stand off what was counted, since the chain's low-pass is designed at run time. A
// line that opens "[ measured ]" is what this run counted. What takes hundreds of notes runs on the
// hosted legs alone.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include <gtest/gtest.h>

#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae/iir_cascade.h"
#include "catenae/rms_meter.h"
#include "catenae/sanitize.h"
#include "catenae/span.h"
#include "catenae/tap.h"
#include "catenae/xorshift.h"
#include "catinuum/yin.h"

namespace {

    using catinuum::yin_result;

    /// The usual detector: 40 Hz, a result every 10 ms and a window of 30 ms at 12 kHz.
    using usual = catinuum::yin<float, 1, 300, 120, 360>;

    constexpr std::size_t k_hop       = usual::hop_frames;
    constexpr std::size_t k_window    = usual::window_frames;
    constexpr float       k_threshold = 0.1F;

    /// The usual detector of the paper's threshold and a highest pitch of 0.175 cycles per sample.
    usual usual_detector() {
        const auto made = usual::from_spec(catinuum::yin_spec<float>{}.with_highest(0.175F));
        if (!made) {
            ADD_FAILURE() << "the usual detector's spec is refused";
        }
        return *made;
    }


    // --- Sines and powers of two, by series ------------------------------------------------------

    constexpr double k_two_pi = 6.283185307179586476925;
    constexpr double k_ln_two = 0.693147180559945309417;

    /// The cosine and the sine of an angle.
    struct turned {
        double cos;
        double sin;
    };

    /// The cosine and sine of `turns` turns. The turn's fraction is taken to within an eighth of a turn
    /// of a whole quarter, both series are summed there, where their terms after the ninth are under
    /// 1e-18, and the quarters are put back by signs.
    turned of_turns(double turns) noexcept {
        const double part    = turns - std::floor(turns);
        const double quarter = std::floor(part * 4.0 + 0.5);
        const double a       = k_two_pi * (part - quarter / 4.0);
        const double a2      = a * a;
        double       odd     = a;
        double       even    = 1.0;
        double       s       = a;
        double       c       = 1.0;
        for (int n = 1; n <= 9; ++n) {
            even *= -a2 / ((2.0 * n - 1.0) * (2.0 * n));
            odd *= -a2 / ((2.0 * n) * (2.0 * n + 1.0));
            c += even;
            s += odd;
        }
        const int quarters = static_cast<int>(quarter) % 4;
        if (quarters == 1) {
            return {-s, c};
        }
        if (quarters == 2) {
            return {-c, -s};
        }
        if (quarters == 3) {
            return {s, -c};
        }
        return {c, s};
    }

    /// 2 to the power `x`: the nearest whole power by the exponent, which is exact, and the rest, at
    /// most half a power, by the exponential's series, whose terms after the 16th are under 1e-20.
    double two_to(double x) noexcept {
        const double whole = std::floor(x + 0.5);
        const double y     = (x - whole) * k_ln_two;
        double       term  = 1.0;
        double       sum   = 1.0;
        for (int n = 1; n <= 16; ++n) {
            term *= y / n;
            sum += term;
        }
        return std::ldexp(sum, static_cast<int>(whole));
    }

    /// The next draw of `word`, uniform on [0, 1).
    double drawn(std::uint32_t& word) noexcept {
        return static_cast<double>(catenae::xorshift32_next(word) >> 8U) * catenae::xorshift_unit;
    }


    // --- A sound of partials ---------------------------------------------------------------------

    enum class sound { sine, saw, pulse };

    const char* name_of(sound kind) noexcept {
        if (kind == sound::sine) {
            return "sine";
        }
        return kind == sound::saw ? "saw" : "pulse";
    }

    /// The most partials a sound here has: those of 41 Hz under 20 kHz, and on a board, whose stack is
    /// small, those of the saws it runs, none under 1280 Hz.
#if defined(CATENAE_TEST_EMULATED)
    constexpr std::size_t k_most_partials = 16;
#else
    constexpr std::size_t k_most_partials = 488;
#endif

    /// A sound whose first partial follows a pitch that may move, as a sum of sines. A `saw`'s partials
    /// fall as 1 / h, a `pulse`'s are all of one level, and a `sine` is the first alone. They run to the
    /// lower of 20 kHz and 0.45 of the rate at `highest`, the highest pitch the sound reaches. Each has
    /// a phase of its own, drawn from `word`; with no word they are in phase, and the sound is the wave
    /// itself. The first partial's phase is the sum of the pitch over the frames, so a pitch that jumps
    /// leaves no step in the sound.
    class partials {
      public:
        partials(sound kind, double rate, double highest, std::uint32_t* word, double level = 0.1) noexcept
        : m_rate{rate} {
            const double top = std::min(20000.0, 0.45 * rate);
            if (kind != sound::sine) {
                m_count = std::min(k_most_partials, std::max<std::size_t>(1, static_cast<std::size_t>(top / highest)));
            }
            const double together = kind == sound::pulse ? 0.25 : 0.0;
            for (std::size_t h = 0; h < m_count; ++h) {
                const double a  = kind == sound::saw ? level / static_cast<double>(h + 1) : level;
                const turned at = of_turns(word != nullptr ? drawn(*word) : together);
                m_cos[h]        = a * at.cos;
                m_sin[h]        = a * at.sin;
            }
        }

        /// The sound's next `frames` frames into `out`, the first of them frame `from`; `hertz(n)` is
        /// the pitch at frame `n`. Partial h + 1 at a frame is partial h turned by the first one's
        /// angle there, 64 frames at a time.
        template <typename Pitch>
        void make(const Pitch& hertz, std::size_t from, float* out, std::size_t frames) noexcept {
            for (std::size_t done = 0; done < frames;) {
                const std::size_t n = std::min(k_at_a_time, frames - done);
                for (std::size_t i = 0; i < n; ++i) {
                    const turned t = of_turns(turns_at(hertz(from + done + i)));
                    m_turn_cos[i]  = t.cos;
                    m_turn_sin[i]  = t.sin;
                }
                sum_into(out + done, n);
                done += n;
            }
        }

      private:
        static constexpr std::size_t k_at_a_time = 64;

        /// The first partial's phase at the next frame, in turns, whose pitch is `now`: the mean of
        /// this frame's pitch and the one before's is added, and the first frame stands at 0.
        double turns_at(double now) noexcept {
            if (m_started) {
                m_turns += (now + m_before) / 2.0 / m_rate;
                m_turns -= std::floor(m_turns);
            }
            m_started = true;
            m_before  = now;
            return m_turns;
        }

        /// The `n` frames whose first partial's cosines and sines are held, into `out`.
        void sum_into(float* out, std::size_t n) noexcept {
            std::array<double, k_at_a_time> real{};
            std::array<double, k_at_a_time> imaginary{};
            std::array<double, k_at_a_time> sum{};
            real.fill(1.0);
            for (std::size_t h = 0; h < m_count; ++h) {
                const double c = m_cos[h];
                const double s = m_sin[h];
                for (std::size_t i = 0; i < n; ++i) {
                    const double re = real[i] * m_turn_cos[i] - imaginary[i] * m_turn_sin[i];
                    const double im = real[i] * m_turn_sin[i] + imaginary[i] * m_turn_cos[i];
                    real[i]         = re;
                    imaginary[i]    = im;
                    sum[i] += c * im + s * re;
                }
            }
            for (std::size_t i = 0; i < n; ++i) {
                out[i] = static_cast<float>(sum[i]);
            }
        }

        double                              m_rate;
        double                              m_turns   = 0.0;
        double                              m_before  = 0.0;
        bool                                m_started = false;
        std::size_t                         m_count   = 1;
        std::array<double, k_most_partials> m_cos{};
        std::array<double, k_most_partials> m_sin{};
        std::array<double, k_at_a_time>     m_turn_cos{};
        std::array<double, k_at_a_time>     m_turn_sin{};
    };


    // --- The chain -------------------------------------------------------------------------------

    /// One chain's memory and the buffers of a call, by the chain's type: static, since a board has no
    /// stack for them, and one of each however many tests drive that chain.
    template <typename Chain, std::size_t Factor>
    struct held {
        static_assert(Chain::max_outputs_for(k_hop * Factor) <= 2 * k_hop, "a call's output fits its buffer");

        static inline catenae::memory_of<Chain>         memory{};
        static inline std::array<float, k_hop * Factor> in{};
        static inline std::array<float, 2 * k_hop>      out{};
    };

    /// `chain`, which brings the rate down by `Factor`, from rest over `hops` hops of the detector, a
    /// hop a call, so that every result is seen. `source(out, from, frames)` writes the host's frames
    /// from frame `from`; `sink(h, state)` reads the chain's state after hop `h`, whose last frame is
    /// the host's frame (h + 1) * 120 * Factor - 1.
    template <std::size_t Factor, typename Chain, typename Source, typename Sink>
    void drive(const Chain& chain, std::size_t hops, const Source& source, const Sink& sink) {
        using storage              = held<Chain, Factor>;
        constexpr std::size_t call = k_hop * Factor;
        chain.reset(storage::memory.state);
        for (std::size_t h = 0; h < hops; ++h) {
            source(storage::in.data(), h * call, call);
            static_cast<void>(chain.process(storage::memory, catenae::span<const float>(storage::in.data(), call),
                                            catenae::span<float>(storage::out.data(), Chain::max_outputs_for(call))));
            sink(h, storage::memory.state);
        }
    }

    /// The chain ahead of the detector: `sanitize`, the recursive decimator by `Factor` and a low-pass
    /// of second order at 0.2 cycles per sample of the detector's rate.
    template <std::size_t Factor>
    auto chain_ahead() {
        const auto low = catenae::butterworth_design<float, 2>::from_spec(catenae::butterworth_spec{}.with_cutoff(0.2));
        if (!low) {
            ADD_FAILURE() << "the low-pass's spec is refused";
        }
        return catenae::sanitize<float, 1>{} | catenae::iir_down_by<float, 1, Factor, catenae::economy>{}
               | catenae::butterworth<float, 1, 2>{*low};
    }

    /// The usual detector behind the chain by `Factor`, driven as `drive` drives it; `sink(h, result)`
    /// takes each hop's result. It returns the frames the chain puts ahead of the detector, in the
    /// detector's own.
    template <std::size_t Factor, typename Source, typename Sink>
    double behind_the_chain(std::size_t hops, const Source& source, const Sink& sink) {
        const auto chain = chain_ahead<Factor>() | catenae::tap{usual_detector()};
        using chain_type = decltype(chain);
        drive<Factor>(chain, hops, source, [&](std::size_t h, const auto& state) {
            sink(h, catenae::stage<usual>(chain).analyzer().result(chain_type::template stage_state<usual>(state))[0]);
        });
        return static_cast<double>(chain.template latency_before<usual>().nominal);
    }

    /// How far a period of `period` frames at `rate` lies from `hertz`, in cents: above 0 where it
    /// reads sharp.
    double cents_from(double period, double rate, double hertz) noexcept {
        return 1200.0 * std::log2(rate / period / hertz);
    }

    /// Whether `value` lies on [`from`, `to`].
    bool within(double value, double from, double to) noexcept {
        return value >= from && value <= to;
    }


    // --- A change of note ------------------------------------------------------------------------

    /// The two notes of a change, in hertz, and their common fundamental, 0 where it is not looked for.
    struct notes {
        double upper;
        double lower;
        double common;
    };

    /// What one change read wrong: a pitch over 50 cents from both notes, sorted as the common
    /// fundamental's (within 50 cents of it), one between the two notes, or another. Another that is
    /// over 6 ms after the change is late, and a late one that is not within 50 cents of an octave
    /// under the new note is a stray.
    struct change {
        bool   wrong         = false;
        bool   shared        = false;
        bool   between       = false;
        bool   other         = false;
        bool   other_late    = false;
        bool   other_stray   = false;
        double shared_until  = 0.0; ///< the age of the last of each kind, in ms after the change
        double between_until = 0.0;
        double other_until   = 0.0;
        double late_from     = 1e9;  ///< the age of the first late one
        float  shallowest    = 0.0F; ///< the greatest aperiodicity a wrong pitch had

        /// Takes another pitch, of `period` frames, `age` ms after the change to the note `now`.
        void take_other(double now, double age, double period) noexcept {
            other       = true;
            other_until = std::max(other_until, age);
            if (age > 6.0) {
                other_late  = true;
                other_stray = other_stray || std::fabs(cents_from(period, 12000.0, now / 2.0)) > 50.0;
                late_from   = std::min(late_from, age);
            }
        }

        /// Takes the result `r`, which ended `age` ms after the change to the note `now`.
        void take(const notes& of, double now, double age, const yin_result<float>& r) noexcept {
            if (!(r.period > 0.0F)) {
                return;
            }
            const double period = static_cast<double>(r.period);
            if (std::fabs(cents_from(period, 12000.0, of.upper)) <= 50.0
                || std::fabs(cents_from(period, 12000.0, of.lower)) <= 50.0) {
                return;
            }
            const double pitch  = 12000.0 / period;
            const bool   common = of.common > 0.0 && std::fabs(cents_from(period, 12000.0, of.common)) <= 50.0;
            const bool   inside = pitch < of.upper && pitch > of.lower;
            wrong               = true;
            shallowest          = std::max(shallowest, r.aperiodicity);
            if (common) {
                shared       = true;
                shared_until = std::max(shared_until, age);
            }
            if (inside) {
                between       = true;
                between_until = std::max(between_until, age);
            }
            if (!common && !inside) {
                take_other(now, age, period);
            }
        }
    };

    /// What a row of changes between two notes counted: the changes with a wrong pitch of each kind.
    struct changes {
        int    count         = 0;
        int    wrong         = 0;
        int    shared        = 0;
        int    between       = 0;
        int    other         = 0;
        int    other_late    = 0;
        int    other_stray   = 0;
        double shared_until  = 0.0;
        double between_until = 0.0;
        double other_until   = 0.0;
        double late_from     = 1e9;
        float  shallowest    = 0.0F;

        void add(const change& one) noexcept {
            ++count;
            wrong += one.wrong ? 1 : 0;
            shared += one.shared ? 1 : 0;
            between += one.between ? 1 : 0;
            other += one.other ? 1 : 0;
            other_late += one.other_late ? 1 : 0;
            other_stray += one.other_stray ? 1 : 0;
            shared_until  = std::max(shared_until, one.shared_until);
            between_until = std::max(between_until, one.between_until);
            other_until   = std::max(other_until, one.other_until);
            late_from     = std::min(late_from, one.late_from);
            shallowest    = std::max(shallowest, one.shallowest);
        }
    };

    /// A row of `count` changes at 48 kHz by 4: a saw, its partials' phases drawn, that sounds one of
    /// `upper` and `upper` / `ratio` for 100 ms and more and then jumps to the other, up and down in
    /// turn, the instants of the jumps spread over two hops. `parts` is the upper note over the notes'
    /// common fundamental, 0 where that is not looked for. Every result that ends after the jump, to
    /// 60 ms after it, is sorted.
    changes change_notes(const char* interval, double upper, double ratio, int parts, int count, std::uint32_t seed) {
        constexpr std::size_t call  = k_hop * 4;
        constexpr std::size_t start = 10 * call;
        constexpr std::size_t hops  = 18;
        const notes           of{upper, upper / ratio, parts > 0 ? upper / parts : 0.0};
        std::uint32_t         word = catenae::xorshift32_start(seed, 0);
        changes               all;
        for (int i = 0; i < count; ++i) {
            const double      before = i % 2 != 0 ? of.upper : of.lower;
            const double      after  = i % 2 != 0 ? of.lower : of.upper;
            const std::size_t on = start + static_cast<std::size_t>(i) * (2 * call) / static_cast<std::size_t>(count);
            partials          saw(sound::saw, 48000.0, of.upper, &word);
            change            one;
            behind_the_chain<4>(
                hops,
                [&](float* out, std::size_t from, std::size_t frames) {
                    saw.make([&](std::size_t n) { return n < on ? before : after; }, from, out, frames);
                },
                [&](std::size_t h, const yin_result<float>& r) {
                    const std::size_t end = (h + 1) * call;
                    if (end > on) {
                        one.take(of, after, static_cast<double>(end - on) / 48.0, r);
                    }
                });
            all.add(one);
        }
        std::printf("[ measured ] a saw between %.0f Hz and a %s below, %d changes: a wrong pitch in %d; the common "
                    "fundamental in %d, to %.1f ms; one between in %d, to %.1f ms; another in %d, to %.1f ms, %d of "
                    "them later than 6 ms",
                    upper, interval, all.count, all.wrong, all.shared, all.shared_until, all.between, all.between_until,
                    all.other, all.other_until, all.other_late);
        if (all.other_late > 0) {
            std::printf(", from %.1f ms, all but %d an octave under the new note", all.late_from, all.other_stray);
        }
        std::printf("; the greatest aperiodicity %.4f\n", static_cast<double>(all.shallowest));
        return all;
    }

    // The notes are a fifth apart, so their common fundamental is an octave under the lower one. Under
    // 1320 Hz that is 440 Hz, 27.3 frames, inside the threshold's share of the window, 36 frames: every
    // change reads it, for as long as the window holds both notes, 30 ms. Under 1000 Hz it is 36.0
    // frames, at the edge, and about half the changes read it. Under 660 Hz it is 54.5 frames, and a few
    // of 1,200 read it, and only just after the change.
    // @relation(CTN-YIN-023, scope=function)
    TEST(yin_limits_notes, AChangeOfNoteReadsTheCommonFundamental) {
#if defined(CATENAE_TEST_EMULATED)
        constexpr int count = 4; // a board has time for four changes
#else
        constexpr int count = 240;
#endif
        const changes high = change_notes("fifth", 1320.0, 1.5, 3, count, 7);
        EXPECT_GE(high.shared * 100, count * 97);
        EXPECT_TRUE(within(high.shared_until, 24.0, 31.0)) << high.shared_until;
        EXPECT_LT(high.shallowest, k_threshold);
#if !defined(CATENAE_TEST_EMULATED)
        const changes edge = change_notes("fifth", 1000.0, 1.5, 3, 240, 7);
        EXPECT_TRUE(within(edge.shared, 100, 175)) << edge.shared;
        EXPECT_TRUE(within(edge.shared_until, 24.0, 31.0)) << edge.shared_until;
        EXPECT_LT(edge.shallowest, k_threshold);
        const changes low = change_notes("fifth", 660.0, 1.5, 3, 1200, 11);
        EXPECT_TRUE(within(low.shared, 1, 25)) << low.shared;
        EXPECT_LT(low.shared_until, 8.0);
        EXPECT_LT(low.shallowest, k_threshold);
#endif
    }

    // A whole tone under 1320 Hz and under 1760 Hz reads a pitch between the two notes at every change,
    // for some 23 ms; under 1000 Hz at a third of them. A minor third under 1760 Hz does at a few.
    // @relation(CTN-YIN-024, scope=function)
    TEST(yin_limits_notes, AWholeToneReadsBetween) {
#if defined(CATENAE_TEST_EMULATED)
        constexpr int count = 4; // a board has time for four changes
#else
        constexpr int count = 240;
#endif
        const double  tone = two_to(2.0 / 12.0);
        const changes high = change_notes("whole tone", 1320.0, tone, 0, count, 7);
        EXPECT_GE(high.between * 100, count * 97);
        EXPECT_TRUE(within(high.between_until, 18.0, 26.0)) << high.between_until;
        EXPECT_LT(high.shallowest, k_threshold);
#if !defined(CATENAE_TEST_EMULATED)
        const changes higher = change_notes("whole tone", 1760.0, tone, 0, 240, 7);
        EXPECT_GE(higher.between, 233);
        EXPECT_TRUE(within(higher.between_until, 18.0, 26.0)) << higher.between_until;
        const changes lower = change_notes("whole tone", 1000.0, tone, 0, 240, 7);
        EXPECT_TRUE(within(lower.between, 55, 125)) << lower.between;
        EXPECT_LT(lower.between_until, 26.0);
        const changes third = change_notes("minor third", 1760.0, 6.0 / 5.0, 6, 240, 7);
        EXPECT_TRUE(within(third.between, 1, 24)) << third.between;
        EXPECT_LT(third.between_until, 27.0);
        EXPECT_LT(std::max(higher.shallowest, std::max(lower.shallowest, third.shallowest)), k_threshold);
#endif
    }

#if !defined(CATENAE_TEST_EMULATED)

    // A major sixth under 1320 Hz and under 1000 Hz reads a pitch that is neither note, nor their common
    // fundamental, nor between them at some 1 change in 15, in the 6 ms after it. Once in 240 it reads
    // one later, an octave under the new note as the last of the old one leaves the window, 29 ms after
    // the change: a row has at most a few of these, and no late pitch of any other kind. Where both
    // notes are under 440 Hz a row of 240 has a few such changes at most, each within 6 ms.
    // @relation(CTN-YIN-025, scope=function)
    TEST(yin_limits_notes, AChangeOfNoteCanReadAnotherPitch) {
        const changes high = change_notes("major sixth", 1320.0, 5.0 / 3.0, 5, 240, 7);
        EXPECT_TRUE(within(high.other, 6, 36)) << high.other;
        const changes mid = change_notes("major sixth", 1000.0, 5.0 / 3.0, 5, 240, 7);
        EXPECT_TRUE(within(mid.other, 5, 34)) << mid.other;
        EXPECT_LE(high.other_late + mid.other_late, 3);
        EXPECT_EQ(high.other_stray + mid.other_stray, 0);
        EXPECT_GT(std::min(high.late_from, mid.late_from), 24.0);
        EXPECT_LT(std::max(high.other_until, mid.other_until), 31.0);
        EXPECT_LT(std::max(high.shallowest, mid.shallowest), k_threshold);
        const std::array<changes, 3> low{change_notes("major third", 330.0, 5.0 / 4.0, 5, 240, 7),
                                         change_notes("tempered fourth", 330.0, two_to(5.0 / 12.0), 4, 240, 7),
                                         change_notes("major sixth", 330.0, 5.0 / 3.0, 5, 240, 7)};
        for (const changes& row : low) {
            EXPECT_LE(row.other, 8);
            EXPECT_EQ(row.other_late, 0);
            EXPECT_LT(row.shallowest, k_threshold);
        }
    }


    // --- A note's end ----------------------------------------------------------------------------

    /// What one ended note read: a pitch over 50 cents from its own while the window held it, one of
    /// those an octave low, and any pitch from a window that lay wholly after its end.
    struct ending {
        bool early  = false;
        bool octave = false;
        bool late   = false;
    };

    /// What a row of ended notes counted.
    struct endings {
        int    factor      = 0;
        sound  kind        = sound::sine;
        int    notes       = 0;
        int    early       = 0;    ///< notes with a pitch that is not theirs while the window holds them
        int    octave      = 0;    ///< of those, the notes with one an octave low
        double early_until = 0.0;  ///< the last such pitch, ms after the end
        float  shallowest  = 0.0F; ///< the greatest aperiodicity of such a pitch
        int    late        = 0;    ///< notes with a pitch from a window wholly after the end
        int    pitches     = 0;    ///< those pitches
        int    ringing     = 0;    ///< of them, the periods from 5.9 to 6.5 frames
        double late_until  = 0.0;  ///< the last of them, frames of the detector's input after the end
        float  shortest    = 1e9F; ///< their periods, frames
        float  longest     = 0.0F;
        float  deepest     = 1.0F; ///< their least aperiodicity

        /// Takes the result `r` of a note of `hertz`, `age` frames of the detector's input after its
        /// end, the detector's rate `rate`. The window holds the note for its own 360 frames and 12
        /// more, which cover what the chain ahead delays.
        void take(ending& one, double hertz, double rate, double age, const yin_result<float>& r) noexcept {
            if (!(age > 0.0) || !(r.period > 0.0F)) {
                return;
            }
            if (age < static_cast<double>(k_window + 12)) {
                const double off = cents_from(static_cast<double>(r.period), rate, hertz);
                if (std::fabs(off) > 50.0) {
                    one.early   = true;
                    one.octave  = one.octave || std::fabs(off + 1200.0) < 50.0;
                    early_until = std::max(early_until, age / rate * 1000.0);
                    shallowest  = std::max(shallowest, r.aperiodicity);
                }
                return;
            }
            one.late = true;
            ++pitches;
            ringing += r.period >= 5.9F && r.period <= 6.5F ? 1 : 0;
            late_until = std::max(late_until, age);
            shortest   = std::min(shortest, r.period);
            longest    = std::max(longest, r.period);
            deepest    = std::min(deepest, r.aperiodicity);
        }

        void add(const ending& one) noexcept {
            ++notes;
            early += one.early ? 1 : 0;
            octave += one.octave ? 1 : 0;
            late += one.late ? 1 : 0;
        }

        void say() const {
            std::printf("[ measured ] %s by %d, %d notes ended by zeros: %d read a pitch that is not theirs while "
                        "the window holds them, %d of those an octave low, to %.1f ms after the end, the greatest "
                        "aperiodicity %.4f; %d read a pitch from a window wholly after the end",
                        name_of(kind), factor, notes, early, octave, early_until, static_cast<double>(shallowest),
                        late);
            if (late > 0) {
                std::printf(": %d pitches, %d of them from 5.9 to 6.5 frames, all from %.2f to %.2f, the last %.0f "
                            "frames after the end, the least aperiodicity %.4f",
                            pitches, ringing, static_cast<double>(shortest), static_cast<double>(longest), late_until,
                            static_cast<double>(deepest));
            }
            std::printf("\n");
        }
    };

    /// A row of ended notes behind the chain by `Factor` at `rate`: 67 notes from 41 to 1918 Hz by 6 %,
    /// each `kind` in phase at a level of 0.3, held for 60 ms and more and then ended by zeros at each of
    /// 48 places in a hop, 3,216 notes; every result to 50 ms after the end is sorted.
    template <std::size_t Factor>
    endings end_notes(sound kind, double rate) {
        constexpr std::size_t                         places = 48;
        constexpr std::size_t                         before = 6;
        constexpr std::size_t                         hops   = before + 6;
        constexpr std::size_t                         call   = k_hop * Factor;
        static std::array<float, (before + 1) * call> note;
        const double                                  low = rate / static_cast<double>(Factor);
        endings                                       all;
        all.factor   = static_cast<int>(Factor);
        all.kind     = kind;
        double hertz = 41.0;
        for (int i = 0; i < 67; ++i) {
            partials wave(kind, rate, hertz, nullptr, 0.3);
            wave.make([&](std::size_t) { return hertz; }, 0, note.data(), note.size());
            for (std::size_t place = 0; place < places; ++place) {
                const std::size_t on = before * call + place * call / places;
                ending            one;
                behind_the_chain<Factor>(
                    hops,
                    [&](float* out, std::size_t from, std::size_t frames) {
                        for (std::size_t n = 0; n < frames; ++n) {
                            out[n] = from + n < on ? note[from + n] : 0.0F;
                        }
                    },
                    [&](std::size_t h, const yin_result<float>& r) {
                        const double ended = static_cast<double>(on) / static_cast<double>(Factor);
                        all.take(one, hertz, low, static_cast<double>((h + 1) * k_hop) - ended, r);
                    });
                all.add(one);
            }
            hertz *= 1.06;
        }
        all.say();
        return all;
    }

    /// The ten rows, a saw's and a sine's at each of the chain's five factors, run once for the two
    /// tests that read them.
    const std::array<endings, 10>& ended_notes() {
        static const std::array<endings, 10> rows{
            end_notes<2>(sound::saw, 24000.0),   end_notes<3>(sound::saw, 32000.0),
            end_notes<4>(sound::saw, 48000.0),   end_notes<8>(sound::saw, 96000.0),
            end_notes<16>(sound::saw, 192000.0), end_notes<2>(sound::sine, 24000.0),
            end_notes<3>(sound::sine, 32000.0),  end_notes<4>(sound::sine, 48000.0),
            end_notes<8>(sound::sine, 96000.0),  end_notes<16>(sound::sine, 192000.0)};
        return rows;
    }

    // While the window still holds an ended note, a few notes of 3,216 at each factor read a pitch that
    // is not theirs, most of them over the ten rows an octave low, the last some 7 ms after the end.
    // @relation(CTN-YIN-026, scope=function)
    TEST(yin_limits_notes, ANotesEndCanReadAnotherPitch) {
        int early  = 0;
        int octave = 0;
        for (const endings& row : ended_notes()) {
            EXPECT_TRUE(within(row.early, 1, 24)) << name_of(row.kind) << " by " << row.factor << ": " << row.early;
            EXPECT_TRUE(within(row.early_until, 3.0, 10.0)) << name_of(row.kind) << " by " << row.factor;
            EXPECT_LT(row.shallowest, k_threshold);
            early += row.early;
            octave += row.octave;
        }
        std::printf("[ measured ] over the ten rows %d notes read a pitch that is not theirs, %d of them an octave "
                    "low\n",
                    early, octave);
        EXPECT_TRUE(within(early, 40, 130)) << early;
        EXPECT_GT(octave * 2, early);
    }

    // By 3 the chain's own ring is given a pitch after some 50 notes of 3,216, a saw's or a sine's, from
    // a window that begins after the note has ended: nearly all at 6 frames, at an aperiodicity from
    // 0.07 up to the threshold, the last some 400 frames after the end. By 2, 4, 8 and 16 no note is.
    // @relation(CTN-YIN-027, scope=function)
    TEST(yin_limits_notes, TheRingByThreeHasAPitch) {
        for (const endings& row : ended_notes()) {
            if (row.factor != 3) {
                EXPECT_EQ(row.late, 0) << name_of(row.kind) << " by " << row.factor;
                continue;
            }
            EXPECT_TRUE(within(row.late, 28, 90)) << name_of(row.kind) << ": " << row.late;
            EXPECT_GE(row.ringing * 100, row.pitches * 90) << name_of(row.kind);
            EXPECT_TRUE(row.shortest > 5.5F && row.longest < 8.0F) << row.shortest << " to " << row.longest;
            EXPECT_TRUE(row.deepest > 0.06F && row.deepest < 0.08F) << row.deepest;
            EXPECT_TRUE(within(row.late_until, 380.0, 440.0)) << row.late_until;
        }
    }

#endif // CATENAE_TEST_EMULATED


    // --- A pitch that moves ----------------------------------------------------------------------

    /// What a moving pitch's results counted.
    struct moved {
        int    results = 0;
        int    none    = 0;
        int    gross   = 0;   ///< over 316 cents from the pitch at the instant a result describes
        double worst   = 0.0; ///< the rest's greatest distance from it, cents

        void add(const moved& other) noexcept {
            results += other.results;
            none += other.none;
            gross += other.gross;
            worst = std::max(worst, other.worst);
        }
    };

    /// A `kind` at 48 kHz by 4 whose pitch `t` seconds in is `hertz(t)`, at most `highest`, its
    /// partials' phases drawn from `word`, over `hops` hops: every result after the first six, against
    /// the pitch at the instant it describes. That instant is (360 - 1 + period) / 2 frames before the
    /// last frame a result read, and the frames the chain puts ahead of the detector before that.
    template <typename Pitch>
    moved follow(sound kind, const Pitch& hertz, double highest, std::size_t hops, std::uint32_t& word) {
        constexpr double       rate = 48000.0;
        std::array<float, 400> periods{};
        partials               wave(kind, rate, highest, &word);
        moved                  all;
        if (hops > periods.size()) {
            ADD_FAILURE() << hops << " hops";
            return all;
        }
        const double ahead = behind_the_chain<4>(
            hops,
            [&](float* out, std::size_t from, std::size_t frames) {
                wave.make([&](std::size_t n) { return hertz(static_cast<double>(n) / rate); }, from, out, frames);
            },
            [&](std::size_t h, const yin_result<float>& r) { periods[h] = r.period; });
        for (std::size_t h = 6; h < hops; ++h) {
            ++all.results;
            if (!(periods[h] > 0.0F)) {
                ++all.none;
                continue;
            }
            const double period = static_cast<double>(periods[h]);
            const double last   = static_cast<double>((h + 1) * k_hop - 1);
            const double at     = 4.0 * (last - (static_cast<double>(k_window - 1) + period) / 2.0 - ahead);
            const double off    = std::fabs(cents_from(period, 12000.0, hertz(at / rate)));
            all.gross += off > 316.0 ? 1 : 0;
            all.worst = off > 316.0 ? all.worst : std::max(all.worst, off);
        }
        return all;
    }

    /// A glide of `kind` over the four octaves from 80 to 1280 Hz at `speed` octaves a second, up or
    /// down, over the whole hops it lasts, `draws` draws of the partials' phases.
    moved glide(sound kind, double speed, bool up, std::uint32_t draws) {
        const std::size_t hops = static_cast<std::size_t>(4.0 / speed * 48000.0) / (k_hop * 4);
        const double      last = static_cast<double>(hops * k_hop * 4 - 1) / 48000.0;
        moved             all;
        for (std::uint32_t draw = 0; draw < draws; ++draw) {
            std::uint32_t word = catenae::xorshift32_start(5 + draw, 0);
            all.add(follow(
                kind,
                [&](double t) { return 80.0 * two_to(std::min(4.0, std::max(0.0, speed * (up ? t : last - t)))); },
                1280.0, hops, word));
        }
        std::printf("[ measured ] a %s gliding %s at %.0f octaves a second: %d results of %d have no pitch, %d are "
                    "gross, the rest within %.2f cents of the pitch at their instant\n",
                    name_of(kind), up ? "up" : "down", speed, all.none, all.results, all.gross, all.worst);
        return all;
    }

#if !defined(CATENAE_TEST_EMULATED)

    /// The glides of a sine, a saw and a pulse, in that order, at `speed`, up and down, four draws each.
    std::array<moved, 3> glides_at(double speed) {
        std::array<moved, 3> by{};
        std::size_t          k = 0;
        for (const sound kind : {sound::sine, sound::saw, sound::pulse}) {
            by[k].add(glide(kind, speed, true, 4));
            by[k].add(glide(kind, speed, false, 4));
            EXPECT_EQ(by[k].gross, 0) << name_of(kind) << " at " << speed;
            ++k;
        }
        EXPECT_LE(by[0].none, by[1].none) << speed;
        EXPECT_LE(by[1].none, by[2].none) << speed;
        return by;
    }

#endif

    // At 12 octaves a second a saw and a pulse have no pitch at all, and a sine has none in a fifth of
    // its results and reads the rest within 23 cents. At 6 a saw has none in half and a pulse in nine of
    // ten; at 3 a pulse has none in six of ten and a saw loses none; at 1 no sound loses a result. So a
    // sound of stronger high partials loses results sooner.
    // @relation(CTN-YIN-037, scope=function)
    TEST(yin_limits_notes, AFastGlideLosesResults) {
#if defined(CATENAE_TEST_EMULATED)
        const moved saw = glide(sound::saw, 12.0, true, 1); // a board has time for one glide
        EXPECT_EQ(saw.results, 27);
        EXPECT_GE(saw.none, 26);
#else
        const std::array<moved, 3> fastest = glides_at(12.0);
        EXPECT_EQ(fastest[0].results, 216);
        EXPECT_TRUE(within(fastest[0].none, 25, 70)) << fastest[0].none;
        EXPECT_TRUE(within(fastest[0].worst, 14.0, 27.0)) << fastest[0].worst;
        EXPECT_GE(fastest[1].none, 212);
        EXPECT_GE(fastest[2].none, 212);
        const std::array<moved, 3> fast = glides_at(6.0);
        EXPECT_EQ(fast[0].none, 0);
        EXPECT_TRUE(within(fast[1].none, 190, 300)) << fast[1].none;
        EXPECT_TRUE(within(fast[2].none, 395, 480)) << fast[2].none;
        const std::array<moved, 3> slower = glides_at(3.0);
        EXPECT_EQ(slower[1].none, 0);
        EXPECT_TRUE(within(slower[2].none, 520, 730)) << slower[2].none;
        for (const moved& slow : glides_at(1.0)) {
            EXPECT_EQ(slow.results, 3152);
            EXPECT_EQ(slow.none, 0);
        }
#endif
    }

#if !defined(CATENAE_TEST_EMULATED)

    /// Four seconds of a `kind` about `centre` hertz with a vibrato of 50 cents either way at 5.5 Hz, four
    /// draws of the partials' phases.
    moved vibrato(sound kind, double centre) {
        constexpr double wide = 50.0 / 1200.0;
        moved            all;
        for (std::uint32_t draw = 0; draw < 4; ++draw) {
            std::uint32_t word = catenae::xorshift32_start(5 + draw, 0);
            all.add(follow(
                kind, [&](double t) { return centre * two_to(wide * of_turns(5.5 * t).sin); }, centre * two_to(wide),
                400, word));
        }
        std::printf("[ measured ] a %s about %.1f Hz with a vibrato of 50 cents either way at 5.5 Hz: %d results of "
                    "%d have no pitch, %d are gross, the rest within %.2f cents of the pitch at their instant\n",
                    name_of(kind), centre, all.none, all.results, all.gross, all.worst);
        return all;
    }

    // A pulse of partials to 20 kHz has no pitch in seven results of ten about 82 Hz and in six of ten
    // about 110 Hz, and misses none about 220 and 440 Hz; a saw with the same vibrato loses none.
    // @relation(CTN-YIN-028, scope=function)
    TEST(yin_limits_notes, AVibratoOnAPulseTrain) {
        const moved lowest = vibrato(sound::pulse, 82.4);
        EXPECT_EQ(lowest.results, 1576);
        EXPECT_TRUE(within(lowest.none, 920, 1340)) << lowest.none;
        const moved low = vibrato(sound::pulse, 110.0);
        EXPECT_TRUE(within(low.none, 760, 1200)) << low.none;
        EXPECT_LT(low.none, lowest.none);
        for (const double centre : {220.0, 440.0}) {
            const moved pulse = vibrato(sound::pulse, centre);
            EXPECT_EQ(pulse.none, 0) << centre;
            EXPECT_EQ(pulse.gross, 0) << centre;
        }
        for (const double centre : {82.4, 110.0}) {
            const moved saw = vibrato(sound::saw, centre);
            EXPECT_EQ(saw.none, 0) << centre;
            EXPECT_EQ(saw.gross, 0) << centre;
        }
    }


    // --- What the chain takes away ---------------------------------------------------------------

    /// A tone at the input's own Nyquist, a, -a and so on, over a constant b.
    struct nyquist_tone {
        double a;
        double b;

        /// The next of the 200 draws of `word`: a from 0.01 to 1, b from 80 to 200 dB under it.
        static nyquist_tone draw(std::uint32_t& word) noexcept {
            constexpr double decade = 3.321928094887362347870; // log2(10)
            const double     a      = two_to(-2.0 * drawn(word) * decade);
            return {a, a * two_to((-4.0 - 6.0 * drawn(word)) * decade)};
        }

        /// The tone's `frames` frames from frame `from` into `out`.
        void make(float* out, std::size_t from, std::size_t frames) const noexcept {
            const float even = static_cast<float>(a + b);
            const float odd  = static_cast<float>(-a + b);
            for (std::size_t n = 0; n < frames; ++n) {
                out[n] = (from + n) % 2 == 0 ? even : odd;
            }
        }
    };

    /// The draws of 200, behind the chain by `Factor` at `rate`, that are given a pitch in every one of
    /// the last 20 results of a second.
    template <std::size_t Factor>
    int pitched_at_nyquist(double rate) {
        const std::size_t hops = static_cast<std::size_t>(rate) / (k_hop * Factor);
        std::uint32_t     word = catenae::xorshift32_start(5, 0);
        int               held = 0;
        for (int draw = 0; draw < 200; ++draw) {
            const nyquist_tone tone    = nyquist_tone::draw(word);
            int                pitched = 0;
            behind_the_chain<Factor>(
                hops, [&](float* out, std::size_t from, std::size_t frames) { tone.make(out, from, frames); },
                [&](std::size_t h, const yin_result<float>& r) {
                    pitched += h + 20 >= hops && r.period > 0.0F ? 1 : 0;
                });
            held += pitched == 20 ? 1 : 0;
        }
        std::printf("[ measured ] a tone at the input's Nyquist over a constant 80 to 200 dB under it, by %d: %d "
                    "draws of 200 have a pitch in each of the last 20 results of a second\n",
                    static_cast<int>(Factor), held);
        return held;
    }

    /// What an `rms_meter` in a tap just ahead of the detector's reads by 3 at the end of a second of
    /// the same 200 draws, over the draws whose last result has a pitch: the highest level of the
    /// detector's input against the tone's, in dB. It is 0 where no draw has a pitch.
    double level_left_by_three() {
        using meter                   = catenae::rms_meter<float, 1, 120, 360>;
        const auto chain              = chain_ahead<3>() | catenae::tap{meter{}} | catenae::tap{usual_detector()};
        using chain_type              = decltype(chain);
        constexpr std::size_t hops    = 32000 / (k_hop * 3);
        std::uint32_t         word    = catenae::xorshift32_start(5, 0);
        double                highest = -1000.0;
        double                loudest = -1000.0;
        double                softest = 0.0;
        int                   pitched = 0;
        for (int draw = 0; draw < 200; ++draw) {
            const nyquist_tone tone = nyquist_tone::draw(word);
            drive<3>(
                chain, hops, [&](float* out, std::size_t from, std::size_t frames) { tone.make(out, from, frames); },
                [&](std::size_t h, const auto& state) {
                    const auto& pitch = catenae::stage<usual>(chain).analyzer();
                    if (h + 1 < hops
                        || !(pitch.result(chain_type::template stage_state<usual>(state))[0].period > 0.0F)) {
                        return;
                    }
                    const auto&  level = catenae::stage<meter>(chain).analyzer();
                    const double left  = static_cast<double>(
                        meter::dbfs(level.result(chain_type::template stage_state<meter>(state))[0]));
                    highest = std::max(highest, left - 20.0 * std::log10(tone.a));
                    loudest = std::max(loudest, left);
                    softest = std::min(softest, left);
                    ++pitched;
                });
        }
        std::printf("[ measured ] by 3, an rms_meter beside the detector: in the %d draws whose last result has a "
                    "pitch the detector's input is from %.1f to %.1f dBFS, %.1f dB under the tone or lower\n",
                    pitched, softest, loudest, -highest);
        return pitched > 0 ? highest : 0.0;
    }

    // By 3 some draws in ten are given a pitch from the last bits the decimator leaves of a tone it
    // takes away, in every result; by 2, 4, 8 and 16 none is. An `rms_meter` beside the detector reads
    // how little the detector was given: the constant's level, 80 dB and more under the tone.
    // @relation(CTN-YIN-044, scope=function)
    TEST(yin_limits_notes, WhatTheChainRemovesByThree) {
        const int by_three = pitched_at_nyquist<3>(32000.0);
        EXPECT_TRUE(within(by_three, 8, 45)) << by_three;
        EXPECT_EQ(pitched_at_nyquist<2>(24000.0), 0);
        EXPECT_EQ(pitched_at_nyquist<4>(48000.0), 0);
        EXPECT_EQ(pitched_at_nyquist<8>(96000.0), 0);
        EXPECT_EQ(pitched_at_nyquist<16>(192000.0), 0);
        EXPECT_LT(level_left_by_three(), -78.0);
    }

#endif // CATENAE_TEST_EMULATED

} // namespace
