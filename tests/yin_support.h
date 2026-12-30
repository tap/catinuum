/// @file yin_support.h
/// @brief What the pitch detector's battery shares: signals made by integer arithmetic alone, a
/// detector held with its state, and the detector written again as a model that holds the whole
/// input and sums each window from it.
//
// Copyright 2026 Timothy Place
//
// A signal here is whole counts, and a sample a count times a power of two, so a signal is the same
// bits in float and in double on every target, no maths library is in it, and no difference of two
// of its samples is small enough for its square to be subnormal.
//
// The model takes its steps from the requirements' words (requirements/yin.sdoc). It keeps no ring
// and no hop's sums: each window's difference function is summed from the frames themselves, in the
// order the detector's sums are promised in, and the search is over arrays that hold every lag's
// value. Its period is the detector's bit for bit. Its depth of a dip is the parabola's least value
// by another expression than the detector's, so an aperiodicity agrees within a few units in the
// last place and not by the bit.

#ifndef CATINUUM_TESTS_YIN_SUPPORT_H
#define CATINUUM_TESTS_YIN_SUPPORT_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "catenae/span.h"
#include "catenae/tap.h"
#include "catenae/xorshift.h"
#include "catenae_test/audio_path.h"
#include "catinuum/yin.h"

namespace yin_support {

    using catinuum::yin;
    using catinuum::yin_design;
    using catinuum::yin_result;
    using catinuum::yin_spec;


    // --- Bits ------------------------------------------------------------------------------------

    /// A value's bits.
    template <typename T>
    std::uint64_t bits_of(T x) {
        static_assert(std::is_trivially_copyable<T>::value && sizeof(T) <= sizeof(std::uint64_t),
                      "a value of 64 bits at most");
        std::uint64_t out = 0;
        std::memcpy(&out, &x, sizeof(T));
        return out;
    }

    /// Whether two values of one type are one value, without `==` (-Wfloat-equal).
    template <typename T>
    constexpr bool same(T a, T b) noexcept {
        return a <= b && a >= b;
    }

    /// Whether two results, or two states, are the same bytes.
    template <typename R>
    bool same_bytes(const R& a, const R& b) {
        return std::memcmp(&a, &b, sizeof(R)) == 0;
    }

    /// FNV-1a-64 over words, a word a step.
    class fingerprint {
      public:
        /// One more word.
        void add(std::uint64_t word) noexcept {
            m_hash = (m_hash ^ word) * 0x00000100000001b3ull;
        }

        /// Each channel's period and aperiodicity, by their bits.
        template <typename S, std::size_t Ch>
        void add(const std::array<yin_result<S>, Ch>& result) noexcept {
            for (const yin_result<S>& channel : result) {
                add(bits_of(channel.period));
                add(bits_of(channel.aperiodicity));
            }
        }

        /// The fingerprint of the words so far.
        std::uint64_t value() const noexcept {
            return m_hash;
        }

      private:
        std::uint64_t m_hash = 0xcbf29ce484222325ull;
    };


    // --- Signals, by integer arithmetic alone ----------------------------------------------------

    /// A signal as whole counts: a sample is a count times a power of two.
    using counts = std::vector<std::int32_t>;

    /// The weight of a count where no other is given: 2^-15.
    inline constexpr double unit = 0x1p-15;

    /// One cycle of an arch, 4 x (1 - |x|) for x on [-1, 1), at `phase` of 2^32 a cycle: from 0 down to
    /// -32768, up through 0 to 32768 and back to 0. It is near a sine, with odd partials that fall as
    /// the cube of their number.
    constexpr std::int32_t arch(std::uint32_t phase) noexcept {
        const std::int32_t place = static_cast<std::int32_t>(phase >> 16U) - 32768;
        const std::int32_t size  = place < 0 ? -place : place;
        return place * (32768 - size) / 8192;
    }

    /// The phase a frame of a wave whose period is `frames_by` / `by` frames: 2^32 cycles of it.
    constexpr std::uint32_t step_of(std::uint32_t frames_by, std::uint32_t by = 1) noexcept {
        return static_cast<std::uint32_t>((std::uint64_t{by} << 32U) / frames_by);
    }

    /// A wave of `partials` partials, partial h an arch at h times the first's phase and 1 / h of its
    /// level, the first's phase `step` a frame from `start`.
    inline counts wave(std::uint32_t step, std::size_t frames, std::uint32_t partials = 1, std::uint32_t start = 0) {
        counts out(frames);
        for (std::size_t n = 0; n < frames; ++n) {
            const std::uint32_t phase = start + step * static_cast<std::uint32_t>(n);
            std::int32_t        sum   = 0;
            for (std::uint32_t h = 1; h <= partials; ++h) {
                sum += arch(phase * h) / static_cast<std::int32_t>(h);
            }
            out[n] = sum;
        }
        return out;
    }

    /// White noise from catenae's xorshift, uniform within 2^24 / `over` counts either way.
    inline counts noise(std::uint32_t seed, std::size_t frames, std::int32_t over = 512) {
        std::uint32_t word = catenae::xorshift32_start(seed, 0);
        counts        out(frames);
        for (std::int32_t& count : out) {
            count = catenae::xorshift32_centred(word) / over;
        }
        return out;
    }

    /// `frames` frames of one count: a constant, and at 0 silence.
    inline counts level(std::int32_t count, std::size_t frames) {
        return counts(frames, count);
    }

    /// A signal with each count multiplied by `by` and then divided by `over`, toward zero.
    inline counts scaled(const counts& a, std::int32_t by, std::int32_t over = 1) {
        counts out(a.size());
        for (std::size_t n = 0; n < a.size(); ++n) {
            out[n] = a[n] * by / over;
        }
        return out;
    }

    /// Two signals added, frame by frame, to the shorter's length.
    inline counts sum(const counts& a, const counts& b) {
        counts out(std::min(a.size(), b.size()));
        for (std::size_t n = 0; n < out.size(); ++n) {
            out[n] = a[n] + b[n];
        }
        return out;
    }

    /// One signal and then another.
    inline counts then(counts a, const counts& b) {
        a.insert(a.end(), b.begin(), b.end());
        return a;
    }

    /// A signal's samples in `S`: each count times `weight`, a power of two. Exact where a count is
    /// within 2^24, as every signal here is.
    template <typename S>
    std::vector<S> samples(const counts& signal, double weight = unit) {
        std::vector<S> out(signal.size());
        for (std::size_t n = 0; n < signal.size(); ++n) {
            out[n] = static_cast<S>(static_cast<double>(signal[n]) * weight);
        }
        return out;
    }

    /// A signal's samples with last bits of their own: each count times 2^-15 and, 2^-50 at a time, a
    /// draw of 24 bits, added in double, where the sum is exact, and rounded once to `S`. Its squares
    /// and their sums round in double as a signal of counts alone does only in float, so the order of
    /// a sum shows in either format.
    template <typename S>
    std::vector<S> fine(const counts& signal, std::uint32_t seed) {
        std::uint32_t  word = catenae::xorshift32_start(seed, 0);
        std::vector<S> out(signal.size());
        for (std::size_t n = 0; n < signal.size(); ++n) {
            const double last = static_cast<double>(catenae::xorshift32_centred(word)) * 0x1p-50;
            out[n]            = static_cast<S>(static_cast<double>(signal[n]) * unit + last);
        }
        return out;
    }

    /// Channels' samples frame by frame: frame n holds each channel's sample n, to the shortest length.
    template <typename S>
    std::vector<S> interleaved(const std::vector<std::vector<S>>& channels) {
        std::size_t frames = channels.empty() ? 0 : channels[0].size();
        for (const std::vector<S>& channel : channels) {
            frames = std::min(frames, channel.size());
        }
        std::vector<S> out(frames * channels.size());
        for (std::size_t n = 0; n < frames; ++n) {
            for (std::size_t c = 0; c < channels.size(); ++c) {
                out[n * channels.size() + c] = channels[c][n];
            }
        }
        return out;
    }


    // --- A detector at work ----------------------------------------------------------------------

    /// A detector the test expects its designer to make of `spec`; one refused is that one failed
    /// expectation, and the test goes on with the default spec's.
    template <typename Detector>
    Detector made(const typename Detector::spec_type& spec) {
        const auto asked = Detector::from_spec(spec);
        EXPECT_TRUE(asked.has_value());
        return asked.has_value() ? *asked : *Detector::from_spec(typename Detector::spec_type{});
    }

    /// A detector with its state, on the heap since a state is larger than a board's stack takes
    /// twice, brought to rest by its tap over bytes that are no rest.
    template <typename Detector>
    class rig {
      public:
        using state  = typename Detector::state;
        using result = typename Detector::result_type;
        using real   = typename Detector::input_port::value_type;

        static constexpr std::size_t channels = Detector::input_port::channels;
        static constexpr std::size_t hop      = Detector::hop_frames;

        explicit rig(const Detector& detector)
        : m_detector(detector)
        , m_state(std::make_unique<state>()) {
            rest();
        }

        /// At rest again, over bytes that are no rest.
        void rest() {
            std::memset(m_state.get(), 0x5A, sizeof(state));
            catenae::tap<channels, Detector>(m_detector).reset(*m_state);
        }

        Detector& detector() noexcept {
            return m_detector;
        }

        const state& current() const noexcept {
            return *m_state;
        }

        std::uint32_t ready() const noexcept {
            return m_detector.results_ready(*m_state);
        }

        const result& latest() const noexcept {
            return m_detector.result(*m_state);
        }

        /// One call: `frames` frames from `in`.
        void analyze(const real* in, std::size_t frames) noexcept {
            const catenae::span<const real> view(in, frames * channels);
            catenae_test::on_audio_path([&]() noexcept { m_detector.analyze(*m_state, view); });
        }

        /// `frames` frames of `in` from frame `from`, in calls of `call` frames, a hop at most, and
        /// the last call what is left: every result completed, in order, after those of `out`.
        void run(const std::vector<real>& in, std::size_t from, std::size_t frames, std::size_t call,
                 std::vector<result>& out) {
            ASSERT_TRUE(call >= 1 && call <= hop) << "a call of at most a hop completes one result at most";
            ASSERT_LE((from + frames) * channels, in.size());
            for (std::size_t at = from; at < from + frames; at += call) {
                const std::uint32_t before = ready();
                analyze(in.data() + at * channels, std::min(call, from + frames - at));
                if (ready() != before) {
                    out.push_back(latest());
                }
            }
        }

        /// Every result over the whole of `in` from where the detector stands, in calls of `call`.
        std::vector<result> results(const std::vector<real>& in, std::size_t call = hop) {
            std::vector<result> out;
            run(in, 0, in.size() / channels, call, out);
            return out;
        }

      private:
        Detector               m_detector;
        std::unique_ptr<state> m_state;
    };


    // --- The model -------------------------------------------------------------------------------

    /// The lags a detector sums past its longest period.
    inline constexpr std::size_t lags_past = 9;

    /// The reads a lag, and the lags a read takes before its whole lag and after it.
    inline constexpr long reads_a_lag = 32;
    inline constexpr long lags_before = 7;
    inline constexpr long lags_after  = 8;

    /// The lags a design searches and its threshold, as the model takes them.
    template <typename T>
    struct model_design {
        std::uint32_t shortest;
        std::uint32_t longest;
        T             threshold;
    };

    /// A detector type's longest period, in frames.
    template <typename Detector>
    struct longest_period;

    template <typename S, std::size_t Ch, std::size_t Longest, std::size_t Hop, std::size_t Window>
    struct longest_period<yin<S, Ch, Longest, Hop, Window>> : std::integral_constant<std::size_t, Longest> {};

    /// A detector's design as the model takes it.
    template <typename Detector>
    model_design<typename Detector::input_port::value_type> design_of(const Detector& detector) {
        return {detector.design().shortest(), detector.design().longest(), detector.design().threshold()};
    }

    /// Which of the requirements' cases the model met on its way to one result.
    struct model_story {
        bool          silent;   ///< the sum over every lag was not above its floor, or was not finite
        bool          floored;  ///< the dip taken was not above its floor
        bool          beyond;   ///< and a longer dip under the threshold was above its own
        bool          taken;    ///< a dip was taken and is a pitch
        bool          level;    ///< a minimum looked at was level with the lag before it
        bool          bottomed; ///< a depth was under 0 and was held there
        bool          near;     ///< a depth was within the model's own rounding of the threshold
        bool          stopped;  ///< the walk ended at the longest lag with d still falling
        bool          mirrored; ///< a read took a lag below 0
        bool          tied;     ///< a halving found the reads either side equal, and under the least
        bool          held;     ///< the last parabola's lowest point was held at a 64th of a lag
        bool          flat;     ///< the last three reads did not bend upward
        std::uint32_t passed;   ///< minima looked at whose depth was not under the threshold
        std::uint32_t walked;   ///< lags the place walked to d's own minimum
        std::uint32_t shorter;  ///< halvings that moved to the shorter lag
        std::uint32_t longer;   ///< halvings that moved to the longer one
    };

    /// What the model finds in one window.
    template <typename T>
    struct model_result {
        T           period;
        T           aperiodicity;
        model_story story;
    };

    /// Frame `n` of a channel's input from reset: 0 before it.
    template <typename T>
    T frame_of(const std::vector<T>& x, std::ptrdiff_t n) {
        return n < 0 ? T{0} : x[static_cast<std::size_t>(n)];
    }

    /// The difference function of the window that ends with frame `end` - 1 of `x`, a channel's input
    /// from reset, at each lag from 0 to `longest_period` + 9, summed in T in the order the detector's
    /// sums are promised in: each of the window's hops from zero, a frame's term at a time, and the
    /// hops' sums then added oldest first. At lag 0 it holds the sum of the frames' own squares.
    template <typename T>
    std::vector<T> model_difference(const std::vector<T>& x, std::size_t end, std::size_t longest_period,
                                    std::size_t hop, std::size_t window) {
        const auto     first = static_cast<std::ptrdiff_t>(end) - static_cast<std::ptrdiff_t>(window);
        std::vector<T> d(longest_period + lags_past + 1);
        for (std::size_t k = 0; k < d.size(); ++k) {
            T total{};
            for (std::size_t h = 0; h < window / hop; ++h) {
                T part{};
                for (std::size_t j = 0; j < hop; ++j) {
                    const auto n    = first + static_cast<std::ptrdiff_t>(h * hop + j);
                    const T    past = k == 0 ? T{0} : frame_of(x, n - static_cast<std::ptrdiff_t>(k));
                    const T    step = frame_of(x, n) - past;
                    part += step * step;
                }
                total = h == 0 ? part : total + part;
            }
            d[k] = total;
        }
        return d;
    }

    /// The same window's difference function at one lag in double, by the definition alone: one sum
    /// over the window's frames in their order, with no hops.
    template <typename T>
    double plain_difference(const std::vector<T>& x, std::size_t end, std::size_t lag, std::size_t window) {
        const auto first = static_cast<std::ptrdiff_t>(end) - static_cast<std::ptrdiff_t>(window);
        double     total = 0.0;
        for (std::size_t j = 0; j < window; ++j) {
            const auto   n    = first + static_cast<std::ptrdiff_t>(j);
            const double past = lag == 0 ? 0.0 : static_cast<double>(frame_of(x, n - static_cast<std::ptrdiff_t>(lag)));
            const double step = static_cast<double>(frame_of(x, n)) - past;
            total += step * step;
        }
        return total;
    }

    /// The least value of the parabola through `before`, `at` and `after`, a lag apart, held at 0 or
    /// more: at its vertex, `at` less the square of the fall across the three over eight times their
    /// bend. Three values that do not bend upward, which a minimum's never are, give `at`.
    template <typename T>
    T model_depth(T before, T at, T after, model_story& story) {
        const T bend = before - T{2} * at + after;
        if (!(bend > T{0})) {
            return at > T{0} ? at : T{0};
        }
        const T fall  = before - after;
        const T least = at - fall * fall / (T{8} * bend);
        story.bottomed |= least < T{0};
        return least > T{0} ? least : T{0};
    }

    /// The curve `d` read `q` 32nds of a lag from lag 0: the 16 lags from 7 before the whole lag to 8
    /// after it by that 32nd's row, added from the shortest lag up, a lag below 0 taken as its mirror.
    /// The rows are the detector's own constants, reached in its kernel: the test of the rows holds
    /// them to their formula, and a model with rows of its own making would differ from them in a last
    /// bit, and its period with them.
    template <typename T>
    T model_read(const std::vector<T>& d, long q, model_story& story) {
        const long  whole = q / reads_a_lag;
        const auto& row   = catinuum::detail::k_yin_rows<T>[static_cast<std::size_t>(q % reads_a_lag)];
        T           sum{};
        for (long n = 0; n < lags_before + 1 + lags_after; ++n) {
            const long lag = whole - lags_before + n;
            story.mirrored |= lag < 0;
            sum += row[static_cast<std::size_t>(n)] * d[static_cast<std::size_t>(lag < 0 ? -lag : lag)];
        }
        return sum;
    }

    /// The period by the dip at the lag `dip`: the walk to d's own minimum, which stops at `longest`;
    /// five halvings of the step, each to the lower of the reads a step either side where it is less
    /// than the least so far, the shorter lag's where the two are equal; and the lowest point of the
    /// parabola through the last three reads, held within half a 32nd, the middle read's place where
    /// the three do not bend upward.
    template <typename T>
    T model_place(const std::vector<T>& d, std::uint32_t dip, std::uint32_t longest, model_story& story) {
        std::uint32_t lag = dip;
        while (lag < longest && d[lag + 1] < d[lag]) {
            ++lag;
        }
        story.walked  = lag - dip;
        story.stopped = lag == longest && d[lag + 1] < d[lag];
        long q        = reads_a_lag * static_cast<long>(lag);
        T    least    = d[lag];
        for (const long step : {16L, 8L, 4L, 2L, 1L}) {
            const T    below     = model_read(d, q - step, story);
            const T    above     = model_read(d, q + step, story);
            const bool to_longer = above < below;
            const T    lower     = to_longer ? above : below;
            if (lower < least) {
                story.tied |= same(above, below);
                q += to_longer ? step : -step;
                least = lower;
                story.longer += to_longer ? 1U : 0U;
                story.shorter += to_longer ? 0U : 1U;
            }
        }
        const T before = model_read(d, q - 1, story);
        const T after  = model_read(d, q + 1, story);
        const T bend   = before - T{2} * least + after;
        T       point{};
        if (bend > T{0}) {
            const T vertex = (before - after) / (T{2} * bend);
            story.held     = vertex > T{0.5} || vertex < T{-0.5};
            point          = vertex > T{0.5} ? T{0.5} : (vertex < T{-0.5} ? T{-0.5} : vertex);
        }
        else {
            story.flat = true;
        }
        return (static_cast<T>(q) + point) / static_cast<T>(reads_a_lag);
    }

    /// Whether a lag from `from` to the design's longest is a minimum of d' under 1 whose depth is
    /// under the threshold and whose running sum is above its floor: a dip that a search which went
    /// on past a dip under the floor would take.
    template <typename T>
    bool model_beyond(const std::vector<T>& normalized, const std::vector<T>& running, T one_lag, std::uint32_t from,
                      const model_design<T>& design) {
        model_story unused{};
        for (std::uint32_t k = from; k <= design.longest; ++k) {
            const T at = normalized[k];
            if (at <= normalized[k - 1] && at < normalized[k + 1] && at < T{1}
                && model_depth(normalized[k - 1], at, normalized[k + 1], unused) < design.threshold
                && running[k + 1] > one_lag * static_cast<T>(k + 1)) {
                return true;
            }
        }
        return false;
    }

    /// What a search finds in the curve `d`, which holds 0 at lag 0 and d(k) at each lag after it, for
    /// a window of `window` frames whose sum of squares is `energy`.
    template <typename T>
    model_result<T> model_search(const std::vector<T>& d, T energy, std::size_t window, const model_design<T>& design) {
        constexpr T       epsilon = std::numeric_limits<T>::epsilon();
        const std::size_t lags    = d.size() - 1;
        // What one lag can hold of rounding and of underflow.
        const T one_lag =
            T{64} * epsilon * epsilon * energy + T{128} * static_cast<T>(window) * std::numeric_limits<T>::min();
        model_result<T> found{T{0}, T{1}, {}};
        T               total{};
        for (std::size_t k = 1; k <= lags; ++k) {
            total += d[k];
        }
        if (!(total > one_lag * static_cast<T>(lags)) || !(total <= std::numeric_limits<T>::max())) {
            found.story.silent = true;
            return found;
        }
        // d' at every lag to the one past the longest, and the running sum it divides by.
        std::vector<T> running(design.longest + 2);
        std::vector<T> normalized(design.longest + 2, T{1});
        running[1] = d[1];
        for (std::size_t k = 2; k < running.size(); ++k) {
            running[k]    = running[k - 1] + d[k];
            normalized[k] = running[k] > T{0} ? d[k] / running[k] * static_cast<T>(k) : T{1};
        }
        for (std::uint32_t k = design.shortest; k <= design.longest; ++k) {
            const T at = normalized[k];
            if (!(at <= normalized[k - 1] && at < normalized[k + 1] && at < T{1})) {
                continue;
            }
            found.story.level |= same(at, normalized[k - 1]);
            const T depth = model_depth(normalized[k - 1], at, normalized[k + 1], found.story);
            const T apart = depth > design.threshold ? depth - design.threshold : design.threshold - depth;
            found.story.near |= apart <= T{64} * epsilon;
            if (depth < design.threshold) {
                if (!(running[k + 1] > one_lag * static_cast<T>(k + 1))) {
                    found.story.floored = true;
                    found.story.beyond  = model_beyond(normalized, running, one_lag, k + 1, design);
                    found.aperiodicity  = T{1};
                    return found;
                }
                found.story.taken  = true;
                found.period       = model_place(d, k, design.longest, found.story);
                found.aperiodicity = depth;
                return found;
            }
            ++found.story.passed;
            found.aperiodicity = std::min(found.aperiodicity, depth);
        }
        return found;
    }

    /// What a detector of `longest_period`, `hop` and `window` whose design is `design` finds at
    /// frame `end` of the channel `x`, a whole number of hops from reset.
    template <typename T>
    model_result<T> model_at(const std::vector<T>& x, std::size_t end, std::size_t longest_period, std::size_t hop,
                             std::size_t window, const model_design<T>& design) {
        std::vector<T> d      = model_difference(x, end, longest_period, hop, window);
        const T        energy = d[0];
        d[0]                  = T{0};
        return model_search(d, energy, window, design);
    }

    /// What the model finds for `detector` at frame `end` of the channel `x`.
    template <typename Detector>
    model_result<typename Detector::input_port::value_type>
    model_for(const Detector& detector, const std::vector<typename Detector::input_port::value_type>& x,
              std::size_t end) {
        return model_at(x, end, longest_period<Detector>::value, Detector::hop_frames, Detector::window_frames,
                        design_of(detector));
    }

    /// How often the model met each case, over the results a test compared.
    struct model_tally {
        std::size_t results  = 0;
        std::size_t silent   = 0;
        std::size_t floored  = 0;
        std::size_t beyond   = 0;
        std::size_t taken    = 0;
        std::size_t no_dip   = 0; ///< no pitch, and a minimum of the range under 1
        std::size_t none     = 0; ///< no pitch, and no minimum of the range under 1
        std::size_t level    = 0;
        std::size_t bottomed = 0;
        std::size_t near     = 0;
        std::size_t passed   = 0; ///< results that passed a minimum over the threshold
        std::size_t walked   = 0;
        std::size_t stopped  = 0;
        std::size_t mirrored = 0;
        std::size_t tied     = 0;
        std::size_t held     = 0;
        std::size_t flat     = 0;
        std::size_t shorter  = 0;
        std::size_t longer   = 0;

        /// One more result's story.
        template <typename T>
        void add(const model_result<T>& found) {
            const model_story& story = found.story;
            const bool         open  = !story.silent && !story.floored && !story.taken;
            ++results;
            silent += story.silent ? 1U : 0U;
            floored += story.floored ? 1U : 0U;
            beyond += story.beyond ? 1U : 0U;
            taken += story.taken ? 1U : 0U;
            no_dip += open && found.aperiodicity < T{1} ? 1U : 0U;
            none += open && !(found.aperiodicity < T{1}) ? 1U : 0U;
            level += story.level ? 1U : 0U;
            bottomed += story.bottomed ? 1U : 0U;
            near += story.near ? 1U : 0U;
            passed += story.passed > 0 ? 1U : 0U;
            walked += story.walked > 0 ? 1U : 0U;
            stopped += story.stopped ? 1U : 0U;
            mirrored += story.mirrored ? 1U : 0U;
            tied += story.tied ? 1U : 0U;
            held += story.held ? 1U : 0U;
            flat += story.flat ? 1U : 0U;
            shorter += story.shorter > 0 ? 1U : 0U;
            longer += story.longer > 0 ? 1U : 0U;
        }
    };

    /// How far apart two aperiodicities are, in epsilons of their type.
    template <typename T>
    double epsilons_apart(T a, T b) {
        const T apart = a > b ? a - b : b - a;
        return static_cast<double>(apart) / static_cast<double>(std::numeric_limits<T>::epsilon());
    }

} // namespace yin_support

#endif // CATINUUM_TESTS_YIN_SUPPORT_H
