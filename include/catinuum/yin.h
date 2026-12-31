/// @file yin.h
/// @brief `yin`: each channel's period, and how far from periodic it was, every hop: a pitch detector.
///
/// It is steps 1 to 5 of de Cheveigne and Kawahara's YIN ("YIN, a fundamental frequency estimator
/// for speech and music", J. Acoust. Soc. Am. 111(4), 2002). The difference function d(k) is the sum
/// over the last `Window` frames of the square of a frame less the frame k before it, each frame
/// against the past, so nothing waits for a frame to come; d'(k) is d(k) over the mean of d(1) to
/// d(k). The dip taken is the shortest lag of the design's range at which d' has a minimum whose
/// depth, read by a parabola through d' there and its neighbours, is under the threshold; its depth
/// is the aperiodicity. The period is read from d itself: from the dip a search walks to d's own
/// minimum, halves its step five times over reads 1/32 of a lag apart, and ends at a parabola through
/// three of them. A read between lags is Boersma's sinc under a raised cosine ("Accurate short-term
/// analysis of the fundamental frequency and the harmonics-to-noise ratio of a sampled sound", Proc.
/// Institute of Phonetic Sciences 17, 1993, equation 22) over 8 lags a side, from 32 constant rows,
/// where the paper fits a parabola. The paper's step 6 is left out: nothing holds, smooths or votes
/// on results, and a caller who wants a tracker writes one over them.
///
/// No sum is subtracted from. Each frame's term is added at every lag to the hop so far, and at a
/// hop's end the window's hops are added again, oldest first: a loud frame leaves nothing behind once
/// it is out of the frames a result rests on, the window and the `Longest` + 9 before it, and any
/// split of the input gives the same bits. A dip is a pitch only where the running sum of d to the
/// lag after it is above a floor, 64 e^2 E + 128 `Window` m a lag, e the format's epsilon, m its
/// smallest normal value and E the window's sum of squares: what the input's own last bits and
/// underflow can put there. So silence, a constant and a window that holds a sample that is not
/// finite have no pitch, at an aperiodicity of 1.
///
/// It learns no rate: a design's pitches are cycles per sample of the detector's own input, and a
/// period is frames of it. It assumes an input that is finite and band-limited well under its own
/// Nyquist, which a chain ahead of it makes of most inputs: `sanitize`, a decimator that brings the
/// rate near 12 kHz, a low-pass of second order at 0.2 cycles per sample of that rate, then
/// `tap{detector}`. Without `sanitize` one sample that is not finite stays in the recursive filters and
/// there is no pitch until a reset; without the decimator the lags are the full rate's; without the
/// low-pass bright sounds are misread. An `rms_meter` in a tap beside it gives the level. A caller who
/// wants every result passes at most `Hop` of the detector's frames a call; `results_ready` times `Hop`
/// is where the latest ended.
///
/// | Contract    |                                                                                                 |
/// |-------------|-------------------------------------------------------------------------------------------------|
/// | Ports       | `port<S, Ch>` in, none out                                                                      |
/// | Configured  | by a `yin_design<S, Longest>`, the lags searched and the threshold; `set_design()` between      |
/// |             | calls, whole at the next result. Give the highest pitch: at 0 the search starts at 2 frames     |
/// | Made by     | `from_spec(spec)`, a constant expression, in S alone                                            |
/// | Rejects     | `invalid_argument`: a pitch below 0, a member not a number, a threshold not inside (0, 1),      |
/// |             | `lowest` above `highest` where both are given; `out_of_range`: lags that are not                |
/// |             | 2 <= shortest < longest <= `Longest`                                                            |
/// | Results     | every `Hop` frames, over the last `Window` and the `Longest` + 9 before them; a call that ends  |
/// |             | several hops leaves the last alone to read                                                      |
/// | Result      | each channel's period, 0 for no pitch and up to a lag outside the design's lags, and            |
/// |             | aperiodicity, at (`Window` - 1 + period) / 2 frames before the last frame read                  |
/// | State       | past frames, each hop's sums and the hop so far, one curve, the latest result; rests at zero    |
/// |             | (`rests_at_zero`); no workspace                                                                 |
/// | Formats     | float and double                                                                                |
/// | Cost        | by the lags and the frames, not by the range searched; the search in the call that ends a hop   |
/// | Contraction | pinned with it off; under a caller's flags a fused multiply-add can move a sum by an ULP, and a |
/// |             | result with it, and by the split of the input too where a compiler fuses the pass of four       |
/// |             | frames and the pass of one differently                                                          |
/// | Limits      | a room, which takes results and can read a vowel high; a change of note or its end, where the   |
/// |             | notes' common fundamental, a pitch between them or another can be read, and by 3 the ring of    |
/// |             | the chain's own filters; a vibrato on strong high partials and a fast glide, which lose         |
/// |             | results; noise near a tone's level; noise of a narrow band, which is given a pitch; a strong    |
/// |             | second partial, read an octave high; a weak first one; stretched partials, read sharp; a tone   |
/// |             | above the design's range, or above 0.221 cycles per sample whatever the range, which can be     |
/// |             | read as a fraction of itself, unmarked; a sine or a saw below the range, or a tone far under a  |
/// |             | constant, which has none; samples near the largest a float has, and a sample not finite without |
/// |             | `sanitize`, after which the chain has none until a reset; no low-pass; a level outside float's  |
/// |             | 1e-18 to 1e16; the period within 0.01 frame of where the read is least, the most of it by a     |
/// |             | whole lag                                                                                       |
///
/// Its requirements, @reqref{CTN-YIN-001} to @reqref{CTN-YIN-019}, are in `requirements/yin.sdoc`,
/// with its limits after them.
//
// Copyright 2026 Timothy Place

#ifndef CATINUUM_YIN_H
#define CATINUUM_YIN_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

#include "catenae/analyzer_traits.h"
#include "catenae/compiler.h"
#include "catenae/expected.h"
#include "catenae/made.h"
#include "catenae/port.h"
#include "catenae/span.h"
#include "catenae/with.h"
#include "catinuum/detail/yin_kernel.h"
#include "catinuum/namespace.h"

CATINUUM_BEGIN_NAMESPACE


namespace detail {

    /// The format a detector's own parts are in: a stand-in for one it refuses, so that the refusal
    /// prints alone.
    template <typename S>
    using yin_real_t = std::conditional_t<std::is_same<S, double>::value, double, float>;

    /// The formats the detector has. Each refusal stands apart from the class it is asked in, since
    /// Clang finds no member of a class that holds a failed one, and a tap of such a detector would
    /// then print the analyzer contract's refusals beside it.
    template <typename S>
    struct yin_format {
        static_assert(std::is_same<S, float>::value || std::is_same<S, double>::value,
                      "catinuum: a pitch detector is float's or double's: in a fixed-point chain, convert to float or "
                      "double before its tap");

        static constexpr bool k_made = true; ///< read where it is asked
    };

    /// The longest period a type has: 2^17 frames. A period counts 32nds of a lag in the format, and
    /// from 2^18 frames float does not hold the half step past a lag's last 32nd, so a period could
    /// be the longest lag plus 1 itself; at 2^21 frames its designer's four epsilons are a whole lag,
    /// and a design's range could come out inside the one asked. It stands apart, as the format
    /// does, so that a detector and its design print it once.
    template <std::size_t Longest>
    struct yin_period {
        static_assert(Longest <= std::size_t{1} << 17U,
                      "catinuum: a pitch detector's longest period is at most 2^17 frames: a period counts 32nds of a "
                      "lag in the format, and past 2^18 frames float does not hold them");

        static constexpr bool k_made = true; ///< read where it is asked
    };

    /// What no detector compiles without. A window is at most 2^31 frames, and the hop with it, so
    /// each count of frames the state keeps fits its 32 bits.
    template <typename S, std::size_t Ch, std::size_t Longest, std::size_t Hop, std::size_t Window>
    struct yin_checks {
        static_assert(yin_format<S>::k_made, "catinuum: a pitch detector's format");
        static_assert(Ch >= 1, "catinuum: a pitch detector has a channel or more");
        static_assert(Hop >= 1 && Window % Hop == 0,
                      "catinuum: a pitch detector's window is a whole number of its hops, a hop a frame or more: the "
                      "window is summed by hops");
        static_assert(Longest >= 3, "catinuum: a pitch detector's longest period is 3 frames or more: under 3 no lag "
                                    "is left to search");
        static_assert(Window >= Longest,
                      "catinuum: a pitch detector's window is at least its longest period: a shorter one can be wrong "
                      "over part of a period");
        static_assert(yin_period<Longest>::k_made, "catinuum: a pitch detector's longest period");
        static_assert(Window <= std::size_t{1} << 31U,
                      "catinuum: a pitch detector's window is at most 2^31 frames: its counts of frames are 32 bits");

        static constexpr bool k_made = true; ///< read where each is asked
    };

} // namespace detail


/// A channel's pitch. At rest, before the first result, both members read 0, and the detector's
/// `results_ready` is what tells that from a pitch.
template <typename S>
struct yin_result {
    S period;       ///< frames of the detector's input, between lags; 0 for no pitch
    S aperiodicity; ///< on [0, 1]: the depth of the dip taken; with no pitch the least found, 1 with no dip
};


/// What a detector's designer is asked for. A pitch is in cycles per sample of the detector's own
/// input, so the rate is the one a decimator ahead of it leaves. `yin_spec<S>{}` searches as far as
/// the type goes at the paper's threshold, and makes a design in every type: a bound of 0 is the
/// type's own. Give `highest`: at 0 the search starts at a lag of 2 frames. The bounds choose the lags
/// searched and reject no tone: one above `highest` can be read as a fraction of itself.
template <typename S>
struct yin_spec {
    static_assert(detail::yin_format<S>::k_made, "catinuum: a pitch detector's spec");

    using real = detail::yin_real_t<S>; ///< the type its numbers are in: S

    real lowest    = real{0};                ///< the lowest pitch searched for; 0: 1 / `Longest`
    real highest   = real{0};                ///< the highest; 0: the shortest lag the search has, 2 frames
    real threshold = static_cast<real>(0.1); ///< the depth a dip must be under, inside (0, 1)

    /// A copy with this `lowest`.
    constexpr yin_spec with_lowest(real value) const noexcept {
        return catenae::with(*this, &yin_spec::lowest, value);
    }

    /// A copy with this `highest`.
    constexpr yin_spec with_highest(real value) const noexcept {
        return catenae::with(*this, &yin_spec::highest, value);
    }

    /// A copy with this `threshold`.
    constexpr yin_spec with_threshold(real value) const noexcept {
        return catenae::with(*this, &yin_spec::threshold, value);
    }
};


/// The lags a detector searches and its threshold, for a type whose longest period is `Longest`
/// frames. A class, not an aggregate: only `from_spec()` produces one.
template <typename S, std::size_t Longest>
class yin_design {
    static_assert(detail::yin_format<S>::k_made, "catinuum: a pitch detector's design");
    static_assert(detail::yin_period<Longest>::k_made, "catinuum: a pitch detector's design");

  public:
    using real      = detail::yin_real_t<S>; ///< what its designer works in: S
    using spec_type = yin_spec<S>;           ///< what it is made from

    /// The design `spec` asks for, or the card's status. The shortest lag is the whole part of 1 /
    /// `highest`, 2 where `highest` is 0, and the longest 1 / `lowest` raised to a whole lag,
    /// `Longest` where `lowest` is 0: the range is rounded outward. A quotient within four epsilons
    /// of a whole lag, relative, is that lag, so that 1 / `Longest` is a lowest pitch the type has
    /// though its reciprocal rounds. `lowest` above `highest`, both given, is refused and not
    /// rounded outward, which would take some for a range of a lag or two. A pitch above 0 and
    /// under the format's smallest normal value is out of range before it is divided by. It works
    /// in S alone, in a constant expression or at run time, outside the audio path.
    static constexpr catenae::expected<yin_design, catenae::status> from_spec(const spec_type& spec) noexcept {
        if (!(spec.lowest >= real{0} && spec.highest >= real{0} && spec.threshold > real{0}
              && spec.threshold < real{1})) {
            return catenae::unexpected(catenae::status::invalid_argument);
        }
        if (spec.highest > real{0} && spec.lowest > spec.highest) {
            return catenae::unexpected(catenae::status::invalid_argument);
        }
        const real tiny = std::numeric_limits<real>::min(); // under it a pitch's reciprocal can overflow
        if ((spec.lowest > real{0} && spec.lowest < tiny) || (spec.highest > real{0} && spec.highest < tiny)) {
            return catenae::unexpected(catenae::status::out_of_range);
        }
        const real slack = real{4} * std::numeric_limits<real>::epsilon();
        const real limit = static_cast<real>(Longest);
        const real most  = spec.lowest > real{0} ? real{1} / spec.lowest * (real{1} - slack) : limit;
        const real least = spec.highest > real{0} ? real{1} / spec.highest * (real{1} + slack) : real{2};
        if (!(least >= real{2} && least < limit && most <= limit && most > real{2})) {
            return catenae::unexpected(catenae::status::out_of_range);
        }
        std::uint32_t longest_lag = static_cast<std::uint32_t>(most);
        longest_lag += static_cast<real>(longest_lag) < most ? 1U : 0U;
        const std::uint32_t shortest_lag = static_cast<std::uint32_t>(least);
        if (shortest_lag >= longest_lag) {
            return catenae::unexpected(catenae::status::out_of_range);
        }
        return yin_design(shortest_lag, longest_lag, spec.threshold);
    }

    /// The shortest lag searched, in frames: 2 or more.
    constexpr std::uint32_t shortest() const noexcept {
        return m_shortest;
    }

    /// The longest lag searched, in frames: above the shortest and at most `Longest`.
    constexpr std::uint32_t longest() const noexcept {
        return m_longest;
    }

    /// The depth a dip must be under to be taken.
    constexpr real threshold() const noexcept {
        return m_threshold;
    }

  private:
    constexpr yin_design(std::uint32_t shortest_lag, std::uint32_t longest_lag, real depth) noexcept
    : m_shortest{shortest_lag}
    , m_longest{longest_lag}
    , m_threshold{depth} {}

    std::uint32_t m_shortest;
    std::uint32_t m_longest;
    real          m_threshold;
};


/// Each channel's period and aperiodicity over the last `Window` frames of a `port<S, Ch>`, every
/// `Hop`; `Longest` is the longest period, in frames. All five are written: each count is of frames
/// whose sense is the caller's rate. 300, 120 and 360 are 40 Hz, 10 ms and 30 ms at 12 kHz. Seven
/// things do not compile, each with a message of its own: an `S` that is not float or double; no
/// channel; a `Window` that is not a whole number of `Hop`, or a `Hop` of 0; a `Longest` under 3;
/// one above 2^17 frames; a `Window` under `Longest`; and one above 2^31 frames.
template <typename S, std::size_t Ch, std::size_t Longest, std::size_t Hop, std::size_t Window>
class yin {
    static_assert(detail::yin_checks<S, Ch, Longest, Hop, Window>::k_made, "catinuum: a pitch detector");

    using real = detail::yin_real_t<S>;

    static constexpr std::size_t k_channels = Ch >= 1 ? Ch : 1;   ///< the port's channels, or a stand-in for none
    static constexpr std::size_t k_hop      = Hop >= 1 ? Hop : 1; ///< the hop, or a stand-in for one refused
    static constexpr std::size_t k_hops     = Window / k_hop;     ///< the window's hops
    static constexpr std::size_t k_lags     = Longest + detail::k_yin_lags_past;              ///< the last lag summed
    static constexpr std::size_t k_past     = k_lags + detail::k_yin_pass;                    ///< past frames kept
    static constexpr auto        k_pass     = static_cast<std::uint32_t>(detail::k_yin_pass); ///< frames a pass

    using sums = std::array<real, k_lags + 1>; ///< by lag; at lag 0 the frames' own squares

    /// What rounding can put in the difference function at one lag, for each unit of the window's
    /// sum of squares: a difference of 8 epsilon of the input's rms, squared.
    static constexpr real k_rounded =
        real{64} * std::numeric_limits<real>::epsilon() * std::numeric_limits<real>::epsilon();

    /// What underflow can lose at one lag: 128 of the smallest normal value for each frame of the window.
    static constexpr real k_lost = real{128} * std::numeric_limits<real>::min() * static_cast<real>(Window);

  public:
    using input_port  = catenae::port<real, k_channels>;  ///< what it reads
    using result_type = std::array<yin_result<real>, Ch>; ///< each channel's pitch
    using design_type = yin_design<real, Longest>;        ///< the lags searched and the threshold
    using spec_type   = yin_spec<real>;                   ///< what its designer is asked for

    static constexpr std::size_t hop_frames    = k_hop;  ///< a result every `Hop` frames
    static constexpr std::size_t window_frames = Window; ///< over the last `Window`
    static constexpr bool        rests_at_zero = true;   ///< all zero is at rest

    /// The past frames, each hop's sums, the hop so far, a curve and the latest result. The curve
    /// is the channels' to share: a hop's end fills it for each channel in turn, and nothing reads
    /// it after the call.
    struct state {
        std::array<std::array<real, 2 * k_past>, Ch> past;    ///< newest first from `at`, each frame twice
        std::array<std::array<sums, Ch>, k_hops>     hops;    ///< the window's hops, slot by slot
        std::array<sums, Ch>                         running; ///< the hop so far
        sums                                         curve;   ///< a window's difference function
        result_type                                  latest;  ///< the latest result
        std::uint32_t                                at;      ///< where the newest past frame is
        std::uint32_t                                frames;  ///< frames into the hop
        std::uint32_t                                slot;    ///< where the next hop's sums go
        std::uint32_t                                ready;   ///< results since reset, wrapping
    };

    /// A detector of `design`.
    explicit constexpr yin(const design_type& design) noexcept
    : m_design{design} {}

    /// The detector of the design `design_type::from_spec(spec)` makes, or the designer's status.
    /// Outside the audio path.
    static constexpr catenae::expected<yin, catenae::status> from_spec(const spec_type& spec) noexcept {
        return catenae::made<yin>(design_type::from_spec(spec));
    }

    /// The design it runs.
    constexpr const design_type& design() const noexcept {
        return m_design;
    }

    /// A new design, whole at the next result: the sums run to the type's `Longest` whatever the
    /// range, so a design set at any place in a hop finds its window full. Between calls only; it
    /// cannot fail.
    constexpr void set_design(const design_type& design) noexcept {
        m_design = design;
    }

    /// Each frame's terms into the hop so far, at every lag; a result at each hop's end, its search
    /// in the call that ends the hop. Four frames are added in a pass where the call and the hop
    /// both hold four more, and one otherwise: with contraction off the sums are the same bits
    /// either way, so the results do not depend on how the input was split into calls. Under a
    /// caller's flags that holds only where the compiler fuses a multiply and an add in both passes
    /// alike, which none promises.
    void analyze(state& st, catenae::span<const real> in) const noexcept {
        const std::size_t frames = in.size() / k_channels;
        const real* const x      = in.data();
        std::size_t       done   = 0;
        while (done < frames) {
            const bool          four = frames - done >= k_pass && k_hop - st.frames >= k_pass;
            const std::uint32_t n    = four ? k_pass : 1U;
            st.at                    = st.at >= n ? st.at - n : st.at + static_cast<std::uint32_t>(k_past) - n;
            for (std::size_t c = 0; c < Ch; ++c) {
                real* const past = st.past[c].data();
                for (std::size_t i = 0; i < n; ++i) { // the newest of them at `at`
                    const std::size_t a = st.at + (n - 1 - i);
                    const std::size_t b = a < k_past ? a : a - k_past;
                    past[b]             = x[(done + i) * Ch + c];
                    past[b + k_past]    = past[b];
                }
                if (four) {
                    detail::yin_add_four<real, k_lags>(st.running[c].data(), past + st.at);
                }
                else {
                    detail::yin_add_one<real, k_lags>(st.running[c].data(), past + st.at);
                }
            }
            done += n;
            st.frames += n;
            if (st.frames == k_hop) {
                close_hop(st);
            }
        }
    }

    /// The latest result: all zeros before the first.
    const result_type& result(const state& st) const noexcept {
        return st.latest;
    }

    /// Results since reset, a count that wraps. Times `Hop` it is where the latest result ended, in
    /// the detector's frames from reset.
    std::uint32_t results_ready(const state& st) const noexcept {
        return st.ready;
    }

  private:
    /// The hop's sums into the window, then each channel's result from the window's sums: its hops
    /// added lag by lag, oldest first, the oldest copied and not added to zero, and the curve
    /// searched. The window's sum of squares stands at lag 0, where the difference function is 0:
    /// it sets the floor, and a 0 is put in its place before the search, which a read near lag 0
    /// takes.
    void close_hop(state& st) const noexcept {
        st.hops[st.slot] = st.running;
        for (sums& channel : st.running) {
            for (real& sum : channel) {
                sum = real{0};
            }
        }
        st.slot   = st.slot + 1 == k_hops ? 0 : st.slot + 1;
        st.frames = 0;
        ++st.ready;
        real* CATENAE_RESTRICT d = st.curve.data();
        for (std::size_t c = 0; c < Ch; ++c) {
            const real* const oldest = st.hops[st.slot][c].data();
            for (std::size_t k = 0; k <= k_lags; ++k) {
                d[k] = oldest[k];
            }
            for (std::size_t h = 1; h < k_hops; ++h) {
                const std::size_t i = st.slot + h < k_hops ? st.slot + h : st.slot + h - k_hops;
                const real* const s = st.hops[i][c].data();
                for (std::size_t k = 0; k <= k_lags; ++k) {
                    d[k] += s[k];
                }
            }
            const real energy                   = d[0];
            d[0]                                = real{0};
            const detail::yin_found<real> found = detail::yin_search<real, k_lags>(
                d, energy * k_rounded + k_lost, m_design.shortest(), m_design.longest(), m_design.threshold());
            st.latest[c] = {found.period, found.aperiodicity};
        }
    }

    design_type m_design;
};


CATINUUM_END_NAMESPACE


namespace catenae {

    template <typename S, std::size_t Ch, std::size_t Longest, std::size_t Hop, std::size_t Window>
    struct is_analyzer<catinuum::yin<S, Ch, Longest, Hop, Window>> : std::true_type {};

} // namespace catenae

#endif // CATINUUM_YIN_H
