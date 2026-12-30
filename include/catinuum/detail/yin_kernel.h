/// @file yin_kernel.h
/// @brief The pitch detector's kernel: a frame's terms of the difference function at every lag, the
/// search of a window's curve for its pitch, and the rows of weights that read the curve between lags.
//
// Copyright 2026 Timothy Place
//
// de Cheveigne and Kawahara ("YIN, a fundamental frequency estimator for speech and music", J.
// Acoust. Soc. Am. 111(4), 2002), steps 1 to 5. The difference function d(k), equation 6, is the sum
// over a window of the square of a frame less the frame k before it; its cumulative mean normalized
// form, equation 8, is d'(k) = d(k) / ((1 / k) (d(1) + ... + d(k))), and d'(k) is 1 where that sum
// is 0. Step 4 takes the shortest lag at which d' has a minimum whose depth is under a threshold,
// the depth read by a parabola through d' there and its two neighbours. Step 5 reads the period
// from d itself, since a minimum of d' is pulled toward shorter lags by the mean it is divided by.
//
// Where the paper fits a parabola to d, the place is read here by Boersma's sin x / x under a raised
// cosine ("Accurate short-term analysis of the fundamental frequency and the harmonics-to-noise
// ratio of a sampled sound", Proc. Institute of Phonetic Sciences 17, 1993, equation 22): of d and
// not of an autocorrelation, at whole lags, 8 a side, from 32 rows of 16 weights. Each row is
// divided by its own sum, at most 1.63e-4 from 1, so that a constant reads as itself.
//
// The order of every sum here is the detector's bits, and is promised (requirements/yin.sdoc).

#ifndef CATINUUM_DETAIL_YIN_KERNEL_H
#define CATINUUM_DETAIL_YIN_KERNEL_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "catenae/compiler.h"
#include "catinuum/namespace.h"

CATINUUM_BEGIN_NAMESPACE


namespace detail {

    /// The reads a lag: the curve is read at whole multiples of 1 / 32 of a lag.
    inline constexpr std::size_t k_yin_phases = 32;

    /// The whole lags a read takes on each side of its place.
    inline constexpr std::size_t k_yin_side = 8;

    /// The lags summed past a detector's longest period, so that no read passes the last: a read is
    /// at most a whole lag past the longest lag searched, the last parabola's upper one, and takes
    /// `k_yin_side` beyond its place.
    inline constexpr std::size_t k_yin_lags_past = k_yin_side + 1;

    /// The frames one pass over the lags adds, each frame's bits at a time.
    inline constexpr std::size_t k_yin_pass = 4;

    /// Pi, to more digits than a double holds.
    inline constexpr double k_yin_pi = 3.14159265358979323846;

    /// sin(pi x) for x on [0, 1], by 12 terms of its series about 0, x folded onto [0, 1/2]. For
    /// the rows alone, in a constant expression: no detector calls it.
    constexpr double yin_sin_pi(double x) noexcept {
        const double t    = k_yin_pi * (x > 0.5 ? 1.0 - x : x);
        double       term = t;
        double       sum  = t;
        for (int n = 1; n < 12; ++n) {
            term *= -t * t / ((2.0 * n) * (2.0 * n + 1.0));
            sum += term;
        }
        return sum;
    }

    /// Equation 22's weight of the lag `n` whole lags beyond the nearer one on its side, which is
    /// itself `phi` of a lag from the place read: sin(pi u) / (pi u) at u = phi + n, under the half
    /// of a raised cosine that falls to 0 at phi + `k_yin_side`. The cosine is written as
    /// 1 - sin(a / 2)^2, a its angle, so that one series serves both.
    constexpr double yin_weight(double phi, std::size_t n) noexcept {
        const double u = phi + static_cast<double>(n);
        if (!(u > 0.0)) {
            return 1.0;
        }
        const double s = yin_sin_pi(phi) / (k_yin_pi * u) * (n % 2 == 0 ? 1.0 : -1.0);
        const double c = yin_sin_pi(u / (phi + static_cast<double>(k_yin_side)) / 2.0);
        return s * (1.0 - c * c);
    }

    /// The rows: row p holds the weights of a read p / `k_yin_phases` past a whole lag, from the lag
    /// `k_yin_side` - 1 before that one to the lag `k_yin_side` after it.
    template <typename S>
    using yin_rows = std::array<std::array<S, 2 * k_yin_side>, k_yin_phases>;

    /// The rows in S, made in double and each rounded once. A row's weights are divided by their
    /// sum, added from the place outward a pair at a time.
    template <typename S>
    constexpr yin_rows<S> make_yin_rows() noexcept {
        yin_rows<S> rows{};
        for (std::size_t p = 0; p < k_yin_phases; ++p) {
            const double phi = static_cast<double>(p) / static_cast<double>(k_yin_phases);
            double       sum = 0.0;
            for (std::size_t n = 0; n < k_yin_side; ++n) {
                sum += yin_weight(phi, n) + yin_weight(1.0 - phi, n);
            }
            for (std::size_t n = 0; n < k_yin_side; ++n) {
                rows[p][k_yin_side - 1 - n] = static_cast<S>(yin_weight(phi, n) / sum);
                rows[p][k_yin_side + n]     = static_cast<S>(yin_weight(1.0 - phi, n) / sum);
            }
        }
        return rows;
    }

    /// The rows as constants: 2,048 bytes in float. A float detector reads them and computes none.
    template <typename S>
    inline constexpr yin_rows<S> k_yin_rows = make_yin_rows<S>();

    /// Equation 6's terms of the newest frame, `x[0]`, added to the sums `r` at every lag to `Lags`;
    /// `x[k]` is the frame k before it. At lag 0 the frame's own square is added, so `r[0]` is the
    /// sum of squares where d(0), which is 0, would stand.
    template <typename S, std::size_t Lags>
    void yin_add_one(S* CATENAE_RESTRICT r, const S* CATENAE_RESTRICT x) noexcept {
        const S v = x[0];
        r[0] += v * v;
        for (std::size_t k = 1; k <= Lags; ++k) {
            const S d = v - x[k];
            r[k] += d * d;
        }
    }

    /// The terms of the newest four frames, `x[3]` the oldest of them, in one pass over the lags.
    /// At each lag the four are added oldest first, one at a time, so with contraction off the sums
    /// are the bits of four calls of `yin_add_one`, and a detector's results do not depend on which
    /// of the two ran. Under a caller's flags a compiler may fuse a multiply and an add in one of the
    /// two and not in the other, and the two then part by an ULP.
    template <typename S, std::size_t Lags>
    void yin_add_four(S* CATENAE_RESTRICT r, const S* CATENAE_RESTRICT x) noexcept {
        const S v0 = x[3];
        const S v1 = x[2];
        const S v2 = x[1];
        const S v3 = x[0];
        r[0] += v0 * v0;
        r[0] += v1 * v1;
        r[0] += v2 * v2;
        r[0] += v3 * v3;
        for (std::size_t k = 1; k <= Lags; ++k) {
            const S d0  = v0 - x[k + 3];
            const S d1  = v1 - x[k + 2];
            const S d2  = v2 - x[k + 1];
            const S d3  = v3 - x[k];
            S       sum = r[k];
            sum += d0 * d0;
            sum += d1 * d1;
            sum += d2 * d2;
            sum += d3 * d3;
            r[k] = sum;
        }
    }

    /// The lowest point of a parabola through three values a step apart.
    template <typename S>
    struct yin_vertex {
        S place; ///< where it is, in steps from the middle value, held within half a step
        S depth; ///< its value there where the place is not held, as at a dip; not read where it is held
    };

    /// The vertex of the parabola through a, b and c at -1, 0 and 1. Where the three do not bend
    /// upward (a line, a peak, a value that is not a number) it is the middle one, at b.
    template <typename S>
    constexpr yin_vertex<S> yin_vertex_of(S a, S b, S c) noexcept {
        const S bend = a - S{2} * b + c;
        if (!(bend > S{0})) {
            return {S{0}, b};
        }
        const S raw   = (a - c) / (S{2} * bend);
        const S place = raw > S{0.5} ? S{0.5} : (raw < S{-0.5} ? S{-0.5} : raw);
        return {place, b - (a - c) * place / S{4}};
    }

    /// The curve `d` read at `q` / `k_yin_phases` lags: 16 products, summed from the shortest lag
    /// up. A lag below 0 is read as its mirror, which is exact for a steady tone over whole periods
    /// and is reached only by a place under `k_yin_side` lags.
    template <typename S>
    S yin_read(const S* d, std::uint32_t q) noexcept {
        const std::size_t                    whole = q / k_yin_phases;
        const std::array<S, 2 * k_yin_side>& w     = k_yin_rows<S>[q % k_yin_phases];
        S                                    sum   = S{0};
        for (std::size_t n = 0; n < w.size(); ++n) {
            const std::size_t k = whole + n;
            sum += w[n] * d[k >= k_yin_side - 1 ? k - (k_yin_side - 1) : k_yin_side - 1 - k];
        }
        return sum;
    }

    /// The period by the dip of d' at the lag `dip`, 2 or more: where `d` itself is least near it.
    /// d's own minimum is at the dip or at a longer lag, so the search walks up `d` while it falls,
    /// no further than `longest`. From there it halves its step five times, from half a lag to 1 /
    /// `k_yin_phases` of one, each time moving to the lower of the reads a step either side where
    /// one is lower than where it stands, the read before tried first. It ends at the vertex of
    /// the parabola through the reads one step either side of that: 12 reads. The reads reach at most
    /// a lag past `longest`, so `d` holds `longest` + `k_yin_lags_past` lags.
    template <typename S>
    S yin_place(const S* d, std::uint32_t dip, std::uint32_t longest) noexcept {
        while (dip < longest && d[dip + 1] < d[dip]) {
            ++dip;
        }
        constexpr auto phases = static_cast<std::uint32_t>(k_yin_phases);
        std::uint32_t  q      = dip * phases;
        S              least  = d[dip];
        for (std::uint32_t step = phases / 2; step > 0; step /= 2) {
            const std::uint32_t before = q - step;
            const std::uint32_t after  = q + step;
            const S             a      = yin_read(d, before);
            const S             b      = yin_read(d, after);
            if (a < least) {
                q     = before;
                least = a;
            }
            if (b < least) {
                q     = after;
                least = b;
            }
        }
        const S a = yin_read(d, q - 1);
        const S b = yin_read(d, q + 1);
        return (static_cast<S>(q) + yin_vertex_of(a, least, b).place) / static_cast<S>(phases);
    }

    /// What a search finds in one window's curve.
    template <typename S>
    struct yin_found {
        S period;       ///< frames, between lags; 0 for no pitch
        S aperiodicity; ///< the depth of the dip taken; with none, the least depth found, 1 with no dip
    };

    /// Steps 3 to 5 over a window's curve `d`, which holds d(k) at lags 1 to `Lags` and 0 at lag 0,
    /// for the lags `shortest` to `longest`, `longest` + `k_yin_lags_past` at most `Lags`.
    ///
    /// `floor` is what rounding and underflow alone can put in d at one lag. Where the sum of d over
    /// every lag is not above `Lags` of it, or is not finite, the window holds no sound that can be
    /// read: silence, a constant, a sample that is not a number, an overflow. Then there is no
    /// pitch, and the aperiodicity is 1.
    ///
    /// Otherwise d' is followed up the lags, d' at lag 1 being 1. A dip is a lag of the range at
    /// which d' is under 1, at most its value a lag before and under its value a lag after. Its
    /// depth is the parabola's through the three, held at 0 or more. The first dip whose depth is
    /// under `threshold` is taken, and the search ends there. It is a pitch only where the running
    /// sum of d to the lag after it is above the floor for the lags it holds: where it is not there
    /// is no pitch, at an aperiodicity of 1, and no longer dip is looked for, since one that passed
    /// could stand at a multiple of this one's lag. With no dip under the threshold there is no
    /// pitch, and the aperiodicity is the least depth found.
    template <typename S, std::size_t Lags>
    yin_found<S> yin_search(const S* d, S floor, std::uint32_t shortest, std::uint32_t longest, S threshold) noexcept {
        S total = S{0};
        for (std::size_t k = 1; k <= Lags; ++k) {
            total += d[k];
        }
        if (!(total > floor * static_cast<S>(Lags) && total <= std::numeric_limits<S>::max())) {
            return {S{0}, S{1}};
        }
        S sum   = d[1];
        S two   = S{1}; // d' two lags back
        S one   = S{1}; // d' one lag back
        S least = S{1};
        for (std::uint32_t k = 2; k <= longest + 1; ++k) {
            sum += d[k];
            const S             now = sum > S{0} ? d[k] / sum * static_cast<S>(k) : S{1};
            const std::uint32_t dip = k - 1;
            if (one <= two && one < now && one < S{1} && dip >= shortest) {
                const S fitted = yin_vertex_of(two, one, now).depth;
                const S depth  = fitted > S{0} ? fitted : S{0};
                if (depth < threshold) {
                    if (!(sum > floor * static_cast<S>(k))) {
                        return {S{0}, S{1}};
                    }
                    return {yin_place(d, dip, longest), depth};
                }
                least = depth < least ? depth : least;
            }
            two = one;
            one = now;
        }
        return {S{0}, least};
    }

} // namespace detail


CATINUUM_END_NAMESPACE

#endif // CATINUUM_DETAIL_YIN_KERNEL_H
