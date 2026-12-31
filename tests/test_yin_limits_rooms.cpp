/// @file test_yin_limits_rooms.cpp
/// @brief What a room does to the pitch detector: the results it takes, a sung vowel read high and a
/// line of notes read low, each beside the same sound dry (include/catinuum/yin.h).
//
// Copyright 2026 Timothy Place
//
// The room is synthetic, a box of 6 x 4.5 x 3 m by the image method (J. B. Allen and D. A. Berkley,
// "Image method for efficiently simulating small-room acoustics", J. Acoust. Soc. Am. 65(4), 1979,
// equation 10, each image at its nearest frame, with the 100 Hz high-pass of its Appendix B), its six
// walls of one reflection coefficient, and its reverberation time is the one measured of its response
// (the paper's equation 12). The sounds are sums of partials whose pitch is known at every frame. A
// line that opens "[ measured ]" is what a run read. The figures requirements/yin.sdoc quotes of this
// room were read of sounds whose phases and notes another generator drew, so a run reads a figure near
// each of them and not the figure itself.
//
// Each test makes the room and hears three lines of 12 s in it, through transforms of 65,536 frames
// in double. That is the hosted legs' work alone, so on a board this file holds nothing.

#if !defined(CATENAE_TEST_EMULATED)

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <vector>

#include <gtest/gtest.h>

#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae/fft.h"
#include "catenae/iir_cascade.h"
#include "catenae/sanitize.h"
#include "catenae/tap.h"
#include "catenae/xorshift.h"
#include "catinuum/yin.h"

namespace {

    constexpr double      k_pi      = 3.14159265358979323846;
    constexpr double      k_rate    = 48000.0;    ///< the rate the sounds and the room are made at, in hertz
    constexpr std::size_t k_frames  = 12 * 48000; ///< a line: 12 s
    constexpr std::size_t k_lines   = 3;          ///< the lines a test hears
    constexpr std::size_t k_factor  = 4;          ///< the chain's reduction: the detector hears 12 kHz
    constexpr double      k_heard   = k_rate / static_cast<double>(k_factor); ///< the detector's rate, in hertz
    constexpr std::size_t k_hop     = 120;                                    ///< the detector's hop, 10 ms
    constexpr std::size_t k_window  = 360;                                    ///< its window, 30 ms
    constexpr double      k_gross   = 316.0; ///< cents: a pitch further out than this is another pitch
    constexpr float       k_paper   = 0.1f;  ///< the threshold of the detector's default
    constexpr float       k_raised  = 0.2f;  ///< a threshold a caller might raise it to in a room
    constexpr std::size_t k_settled = 8;     ///< the results passed over at a line's start

    /// The usual detector: periods to 300 frames, 40 Hz at 12 kHz.
    using detector = catinuum::yin<float, 1, 300, k_hop, k_window>;

    /// What is sung: partials that fall as a sawtooth's, 1 / h, or those through three resonances, a vowel.
    enum class sound : std::uint8_t {
        saw,
        vowel,
    };

    /// A sound whose pitch is known at every frame.
    struct line {
        std::vector<double>        hertz;  ///< its pitch at each frame
        std::vector<std::uint32_t> note;   ///< the note each frame belongs to
        std::vector<float>         frames; ///< the sound, at 48 kHz
    };

    /// A room's response from a source to a receiver, at 48 kHz.
    struct room {
        std::vector<double> response;      ///< a value a frame, from the instant the source sounds
        double              seconds = 0.0; ///< its reverberation time, measured of the response
        std::size_t         late    = 0;   ///< the frames the direct sound takes to arrive
    };

    /// One axis of a room's images: how far each lies from the receiver along it, and the walls its sound met.
    struct images {
        std::vector<double> offset; ///< metres
        std::vector<int>    walls;  ///< reflections along this axis
    };

    /// What the detector said of a sound: a result a hop, and the frames of its own rate the chain puts ahead
    /// of it.
    struct hearing {
        std::vector<catinuum::yin_result<float>> results;
        double                                   ahead = 0.0;
    };

    /// Results counted against the pitch a line had.
    struct tally {
        std::size_t counted = 0;    ///< results
        std::size_t none    = 0;    ///< of them, those with no pitch
        std::size_t high    = 0;    ///< of the pitched, those over 316 cents high
        std::size_t low     = 0;    ///< and those over 316 cents low
        std::size_t twelfth = 0;    ///< of the high, those within 100 cents of a twelfth above, three times the pitch
        double      squares = 0.0;  ///< the squares of the others' errors, in cents
        float       marked  = 0.0f; ///< the largest aperiodicity of a result that read high or low

        /// The results with a pitch.
        std::size_t pitched() const {
            return counted - none;
        }

        /// The rms error of the pitched results within 316 cents, in cents.
        double rms() const {
            const std::size_t fine = pitched() - high - low;
            return fine == 0 ? 0.0 : std::sqrt(squares / static_cast<double>(fine));
        }
    };

    /// `part` of `whole`, in percent.
    double percent(std::size_t part, std::size_t whole) {
        return whole == 0 ? 0.0 : 100.0 * static_cast<double>(part) / static_cast<double>(whole);
    }

    /// A count as printf's %lu takes it.
    unsigned long count_of(std::size_t n) {
        return static_cast<unsigned long>(n);
    }

    /// The next draw of `rng`, uniform on [0, 1).
    double drawn(std::uint32_t& rng) {
        return static_cast<double>(catenae::xorshift32_next(rng) >> 8U) * catenae::xorshift_unit;
    }


    // --- The sounds ------------------------------------------------------------------------------

    /// Partial `h`'s amplitude where the pitch is `hertz`: 1 / h, and for the vowel that through resonances at
    /// 730, 1090 and 2440 Hz, 60, 90 and 150 Hz wide.
    double partial_amplitude(sound kind, std::size_t h, double hertz) {
        constexpr std::array<std::array<double, 2>, 3> resonances{{{730.0, 60.0}, {1090.0, 90.0}, {2440.0, 150.0}}};
        const double                                   f = static_cast<double>(h) * hertz;
        double                                         a = 1.0 / static_cast<double>(h);
        if (kind == sound::vowel) {
            for (const auto& resonance : resonances) {
                const double square = resonance[0] * resonance[0];
                a *= square / std::hypot(square - f * f, f * resonance[1]);
            }
        }
        return a;
    }

    /// How far a vowel's third partial stands over its first where the pitch is `hertz`, in dB.
    double third_partial(double hertz) {
        return 20.0 * std::log10(partial_amplitude(sound::vowel, 3, hertz) / partial_amplitude(sound::vowel, 1, hertz));
    }

    /// `n` frames of a sound whose pitch at each frame is `hertz`, at a tenth of full scale a unit of
    /// amplitude: its partials to 20 kHz at the highest pitch, each at a phase drawn from `rng` and at
    /// the amplitude it has at the mean pitch, its phase the pitch summed from the first frame.
    void sing(sound kind, const double* hertz, std::size_t n, std::uint32_t& rng, float* out) {
        const double        top   = *std::max_element(hertz, hertz + n);
        const double        mean  = std::accumulate(hertz, hertz + n, 0.0) / static_cast<double>(n);
        const auto          count = std::max<std::size_t>(1, static_cast<std::size_t>(20000.0 / top));
        std::vector<double> sine(count);
        std::vector<double> cosine(count);
        for (std::size_t h = 0; h < count; ++h) {
            const double a  = partial_amplitude(kind, h + 1, mean);
            const double at = 2.0 * k_pi * drawn(rng);
            sine[h]         = a * std::cos(at);
            cosine[h]       = a * std::sin(at);
        }
        double turns = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            if (i > 0) {
                turns += (hertz[i] + hertz[i - 1]) / 2.0 / k_rate;
                turns -= std::floor(turns);
            }
            // Each partial is the one before turned once more by the first's angle.
            const double c  = std::cos(2.0 * k_pi * turns);
            const double s  = std::sin(2.0 * k_pi * turns);
            double       re = 1.0;
            double       im = 0.0;
            double       x  = 0.0;
            for (std::size_t h = 0; h < count; ++h) {
                const double next = re * c - im * s;
                im                = re * s + im * c;
                re                = next;
                x += sine[h] * im + cosine[h] * re;
            }
            out[i] = static_cast<float>(0.1 * x);
        }
    }

    /// A sung line, 12 s: its pitch wanders three quarters of an octave either way about 220 Hz, 0.4
    /// times a second, with a vibrato of 30 cents either way at 5.5 Hz. `which` is the line: the wander
    /// starts that many radians in, and the partials' phases are drawn from its own seed.
    line sung(sound kind, std::size_t which) {
        line l;
        l.hertz.resize(k_frames);
        l.note.assign(k_frames, 0);
        l.frames.resize(k_frames);
        for (std::size_t i = 0; i < k_frames; ++i) {
            const double t      = static_cast<double>(i) / k_rate;
            const double wander = 0.75 * std::sin(2.0 * k_pi * 0.4 * t + static_cast<double>(which));
            l.hertz[i]          = 220.0 * std::exp2(wander + 0.025 * std::sin(2.0 * k_pi * 5.5 * t));
        }
        std::uint32_t rng = catenae::xorshift32_start(20, which);
        sing(kind, l.hertz.data(), k_frames, rng, l.frames.data());
        return l;
    }

    /// A line of notes, 12 s: each 150 to 400 ms long at a semitone drawn from the three octaves above
    /// 110 Hz, one starting where the last stops, each with phases of its own.
    line notes(sound kind, std::size_t which) {
        line l;
        l.hertz.resize(k_frames);
        l.note.resize(k_frames);
        l.frames.assign(k_frames, 0.0f);
        std::uint32_t rng  = catenae::xorshift32_start(20, which);
        std::uint32_t note = 0;
        for (std::size_t at = 0; at < k_frames;) {
            const auto   length   = static_cast<std::size_t>((0.15 + 0.25 * drawn(rng)) * k_rate);
            const double semitone = std::floor(37.0 * drawn(rng));
            const double hertz    = 110.0 * std::exp2(semitone / 12.0);
            const auto   n        = std::min(length, k_frames - at);
            ++note;
            std::fill_n(l.hertz.begin() + static_cast<std::ptrdiff_t>(at), n, hertz);
            std::fill_n(l.note.begin() + static_cast<std::ptrdiff_t>(at), n, note);
            sing(kind, l.hertz.data() + at, n, rng, l.frames.data() + at);
            at += n;
        }
        return l;
    }


    // --- The room --------------------------------------------------------------------------------

    /// The images along one axis of `size` metres that can lie within `reach` of the receiver: the
    /// source's own and its mirror in the wall at 0, each carried by whole rooms either way.
    images along(double size, double source, double receiver, double reach) {
        images    all;
        const int most = static_cast<int>(reach / (2.0 * size)) + 1;
        for (int k = -most; k <= most; ++k) {
            all.offset.push_back(2.0 * k * size + source - receiver);
            all.walls.push_back(2 * std::abs(k));
        }
        for (int k = -most; k <= most; ++k) {
            all.offset.push_back(2.0 * k * size - source - receiver);
            all.walls.push_back(std::abs(k) + std::abs(k - 1));
        }
        return all;
    }

    /// The images' sum, equation 10: each within `reach` at the frame nearest its distance, its
    /// amplitude the walls' coefficient once for each wall met, over 4 pi times the distance.
    std::vector<double> reflections(const std::array<images, 3>& axis, double wall, double reach, std::size_t n) {
        constexpr double    speed = 343.0;
        std::vector<double> h(n + 1, 0.0);
        for (std::size_t i = 0; i < axis[0].offset.size(); ++i) {
            for (std::size_t j = 0; j < axis[1].offset.size(); ++j) {
                for (std::size_t k = 0; k < axis[2].offset.size(); ++k) {
                    const double across = axis[1].offset[j] * axis[1].offset[j] + axis[2].offset[k] * axis[2].offset[k];
                    const double d      = std::sqrt(axis[0].offset[i] * axis[0].offset[i] + across);
                    if (d < reach) {
                        const int met = axis[0].walls[i] + axis[1].walls[j] + axis[2].walls[k];
                        h[static_cast<std::size_t>(std::llrint(d * k_rate / speed))] +=
                            std::pow(wall, met) / (4.0 * k_pi * d);
                    }
                }
            }
        }
        return h;
    }

    /// Appendix B's high-pass at 100 Hz over `h`, in place: the images' sum has a mean a room does not.
    void high_pass(std::vector<double>& h) {
        const double w  = 2.0 * k_pi * 100.0 / k_rate;
        const double r  = std::exp(-w);
        double       y1 = 0.0;
        double       y2 = 0.0;
        for (double& x : h) {
            const double y0 = 2.0 * r * std::cos(w) * y1 - r * r * y2 + x;
            x               = y0 - (1.0 + r) * y1 + r * y2;
            y2              = y1;
            y1              = y0;
        }
    }

    /// The reverberation time of a response, in seconds: twice the time its energy still to come, summed
    /// backward from its end, takes to fall from 5 to 35 dB under the whole.
    double reverberation(const std::vector<double>& h) {
        double total = 0.0;
        for (const double x : h) {
            total += x * x;
        }
        double      left  = 0.0;
        std::size_t by_5  = 0;
        std::size_t by_35 = 0;
        for (std::size_t i = h.size(); i-- > 0;) {
            left += h[i] * h[i];
            const double under = 10.0 * std::log10(left / total + 1e-30);
            by_5               = under < -5.0 ? i : by_5;
            by_35              = under < -35.0 ? i : by_35;
        }
        return 2.0 * static_cast<double>(by_35 - by_5) / k_rate;
    }

    /// The box of 6 x 4.5 x 3 m, its walls' coefficient the one Eyring's formula gives for a
    /// reverberation time of `asked` seconds, which the time measured is not: the source 1.6 m from two
    /// walls and 1.5 m up, the receiver `distance` metres from it at the same height, the response 1.3
    /// times `asked` long.
    room room_of(double asked, double distance) {
        constexpr double                speed = 343.0;
        constexpr std::array<double, 3> size{6.0, 4.5, 3.0};
        constexpr std::array<double, 3> source{1.6, 1.6, 1.5};
        const std::array<double, 3>     receiver{source[0] + 0.8 * distance, source[1] + 0.6 * distance, source[2]};
        const double                    volume  = size[0] * size[1] * size[2];
        const double                    surface = 2.0 * (size[0] * size[1] + size[0] * size[2] + size[1] * size[2]);
        const double                    wall    = std::exp(-12.0 * std::log(10.0) * volume / (speed * surface * asked));
        const auto                      n       = static_cast<std::size_t>(1.3 * asked * k_rate);
        const double                    reach   = speed * static_cast<double>(n) / k_rate;
        std::array<images, 3>           axis;
        for (std::size_t a = 0; a < 3; ++a) {
            axis[a] = along(size[a], source[a], receiver[a], reach);
        }
        room r;
        r.response = reflections(axis, wall, reach, n);
        high_pass(r.response);
        r.seconds = reverberation(r.response);
        r.late    = static_cast<std::size_t>(std::llrint(distance / speed * k_rate));
        return r;
    }


    // --- A sound in the room ---------------------------------------------------------------------

    using bin = catenae::complex<double>;

    constexpr std::size_t k_transform = 65536; ///< the transforms' length, which every engine a build may choose has

    /// Value `i` of a transform's frame: a bin holds two.
    double& value_at(std::vector<bin>& frame, std::size_t i) {
        return i % 2 == 0 ? frame[i / 2].re : frame[i / 2].im;
    }

    /// `x` through `response`, their convolution over the frames of `x`: a piece of `x` at a time, each as
    /// long as leaves the transform room for the response's tail, its spectrum times the response's, and
    /// the pieces' tails added to what follows.
    std::vector<float> through(const std::vector<float>& x, const std::vector<double>& response) {
        std::vector<double>                                  tables(catenae::fft_workspace_size<double>(k_transform));
        std::vector<catenae::fft_plan<double>::scratch_type> scratch(catenae::fft_scratch_size<double>(k_transform));
        const auto plan = catenae::fft_plan<double>::from_spec(catenae::fft_spec{}.with_length(k_transform), tables);
        if (!plan || response.empty() || response.size() > k_transform / 2) {
            ADD_FAILURE() << "no transform of " << k_transform << " frames, or a response it has no room for";
            return {};
        }
        std::vector<bin> spectrum(k_transform / 2 + 1, bin{0.0, 0.0});
        for (std::size_t i = 0; i < response.size(); ++i) {
            value_at(spectrum, i) = response[i];
        }
        plan->forward(spectrum, scratch);
        const std::size_t   step = k_transform + 1 - response.size();
        std::vector<double> sum(x.size() + k_transform, 0.0);
        std::vector<bin>    piece(spectrum.size());
        for (std::size_t at = 0; at < x.size(); at += step) {
            std::fill(piece.begin(), piece.end(), bin{0.0, 0.0});
            for (std::size_t i = 0; i < std::min(step, x.size() - at); ++i) {
                value_at(piece, i) = static_cast<double>(x[at + i]);
            }
            plan->forward(piece, scratch);
            for (std::size_t k = 0; k < piece.size(); ++k) {
                piece[k] = bin{piece[k].re * spectrum[k].re - piece[k].im * spectrum[k].im,
                               piece[k].re * spectrum[k].im + piece[k].im * spectrum[k].re};
            }
            // The inverse leaves the frames times the length, over two to its exponent.
            const double scale = std::ldexp(1.0, plan->inverse(piece, scratch)) / static_cast<double>(k_transform);
            for (std::size_t i = 0; i < k_transform; ++i) {
                sum[at + i] += scale * value_at(piece, i);
            }
        }
        std::vector<float> y(x.size());
        std::transform(sum.begin(), sum.begin() + static_cast<std::ptrdiff_t>(x.size()), y.begin(),
                       [](double v) { return static_cast<float>(v); });
        return y;
    }


    // --- What the detector says ------------------------------------------------------------------

    /// The detector's results over `x`, behind the chain a caller puts ahead of it: `sanitize`, the
    /// cascade down by 4 and a low-pass of second order at 0.2 cycles per sample of the 12 kHz that
    /// leaves, the detector's highest pitch 0.175 of it. A call is one hop of the detector's, so each ends
    /// one result.
    hearing heard(const std::vector<float>& x, float threshold) {
        hearing    h;
        const auto made =
            detector::from_spec(catinuum::yin_spec<float>{}.with_highest(0.175f).with_threshold(threshold));
        const auto low_pass =
            catenae::butterworth_design<float, 2>::from_spec(catenae::butterworth_spec{}.with_cutoff(0.2));
        if (!made || !low_pass) {
            ADD_FAILURE() << "the chain's designs are not made";
            return h;
        }
        const auto chain = catenae::sanitize<float, 1>{} | catenae::iir_down_by<float, 1, k_factor, catenae::economy>{}
                           | catenae::butterworth<float, 1, 2>{*low_pass} | catenae::tap{*made};
        catenae::memory_of<decltype(chain)> memory{};
        chain.reset(memory.state);
        h.ahead                    = static_cast<double>(chain.latency_before<detector>().nominal);
        const auto&           tap  = chain.stage<detector>();
        const auto&           st   = chain.stage_state<detector>(memory.state);
        constexpr std::size_t call = k_hop * k_factor;
        std::vector<float>    out(chain.max_outputs_for(call));
        for (std::size_t at = 0; at + call <= x.size(); at += call) {
            const std::size_t written = chain.process(memory, catenae::span<const float>(x.data() + at, call), out);
            h.results.push_back(tap.result(st)[0]);
            if (written != k_hop || tap.results_ready(st) != h.results.size()) {
                ADD_FAILURE() << "call " << h.results.size() << " did not end one result";
                return h;
            }
        }
        return h;
    }

    /// The line's pitch at `frame`, between frames by a straight line.
    double pitch_at(const line& l, double frame) {
        const auto        at   = static_cast<std::size_t>(frame);
        const std::size_t next = std::min(at + 1, l.hertz.size() - 1);
        return l.hertz[at] + (frame - static_cast<double>(at)) * (l.hertz[next] - l.hertz[at]);
    }

    /// One result with a pitch into `t`: `cents` above the line's.
    void count_pitched(tally& t, double cents, float aperiodicity) {
        if (std::fabs(cents) <= k_gross) {
            t.squares += cents * cents;
            return;
        }
        if (cents > 0.0) {
            ++t.high;
            t.twelfth += std::fabs(cents - 1200.0 * std::log2(3.0)) < 100.0 ? 1U : 0U;
        }
        else {
            ++t.low;
        }
        t.marked = std::max(t.marked, aperiodicity);
    }

    /// The results of `h` into `t`, each against the line's pitch at the instant it describes: half the
    /// window and half the period before the newest frame it read, which in the line is the hop's end
    /// less what the chain and the room's direct sound, `late` frames, put ahead. A result is counted
    /// where the window and the period before it, and four frames more, lie in the line and in one note
    /// of it.
    void count(tally& t, const line& l, const hearing& h, std::size_t late) {
        constexpr auto   factor = static_cast<double>(k_factor);
        constexpr double window = static_cast<double>(k_window);
        for (std::size_t i = k_settled; i < h.results.size(); ++i) {
            const double end =
                static_cast<double>((i + 1) * k_hop * k_factor) - 1.0 - static_cast<double>(late) - h.ahead * factor;
            const double period = k_heard / l.hertz[static_cast<std::size_t>(end)];
            const double first  = end - (window + period + 4.0) * factor;
            if (first < 0.0 || l.note[static_cast<std::size_t>(first)] != l.note[static_cast<std::size_t>(end)]) {
                continue;
            }
            ++t.counted;
            const catinuum::yin_result<float>& said = h.results[i];
            if (!(said.period > 0.0f)) {
                ++t.none;
                continue;
            }
            const double truth = k_heard / pitch_at(l, end - (window - 1.0 + period) / 2.0 * factor);
            count_pitched(t, 1200.0 * std::log2(truth / static_cast<double>(said.period)), said.aperiodicity);
        }
    }

    /// A tally's line of the output.
    void report(const char* what, const tally& t) {
        std::printf("[ measured ] rooms: %s: of %lu results %.1f %% have no pitch; of the %lu with one %.1f %% read "
                    "over 316 cents high and %.1f %% low, the rest within %.1f cents rms\n",
                    what, count_of(t.counted), percent(t.none, t.counted), count_of(t.pitched()),
                    percent(t.high, t.pitched()), percent(t.low, t.pitched()), t.rms());
    }

    /// A sound's three lines, counted dry and in the box.
    struct findings {
        tally                       dry;        ///< no room, at the default threshold
        tally                       dry_raised; ///< no room, at the raised threshold
        tally                       in_room;    ///< in the box, at the default threshold
        tally                       raised;     ///< in the box, at the raised threshold
        std::array<tally, k_lines>  each;       ///< `in_room`, line by line
        std::array<double, k_lines> mean;       ///< each line's mean pitch, in hertz
    };

    /// The box every test here hears in: asked for 0.3 s, it measures 0.38 s, and the receiver is 1 m from
    /// the source.
    room the_box() {
        const room box = room_of(0.3, 1.0);
        std::printf("[ measured ] rooms: the box, its walls set for 0.3 s, measures a reverberation time of %.3f s; "
                    "its response is %lu frames long, and its direct sound arrives %lu frames late\n",
                    box.seconds, count_of(box.response.size()), count_of(box.late));
        EXPECT_NEAR(box.seconds, 0.38, 0.005);
        return box;
    }

    /// The three lines `make` gives, each heard dry and in `box`.
    template <typename Make>
    findings hear_lines(const room& box, const Make& make) {
        findings f{};
        for (std::size_t which = 0; which < k_lines; ++which) {
            const line l  = make(which);
            f.mean[which] = std::accumulate(l.hertz.begin(), l.hertz.end(), 0.0) / static_cast<double>(l.hertz.size());
            count(f.dry, l, heard(l.frames, k_paper), 0);
            count(f.dry_raised, l, heard(l.frames, k_raised), 0);
            const std::vector<float> wet  = through(l.frames, box.response);
            const hearing            said = heard(wet, k_paper);
            count(f.in_room, l, said, box.late);
            count(f.each[which], l, said, box.late);
            count(f.raised, l, heard(wet, k_raised), box.late);
        }
        return f;
    }

    /// What every sound here is dry, with no room: each result counted has a pitch, and none is another pitch.
    void expect_all_read(const tally& dry) {
        EXPECT_GT(dry.counted, 3000U);
        EXPECT_EQ(dry.none, 0U);
        EXPECT_EQ(dry.high + dry.low, 0U);
        EXPECT_LT(dry.rms(), 2.0);
    }


    // --- The limits ------------------------------------------------------------------------------

    // A sung saw, every result after the first eight of each line: dry, each has the line's pitch, within
    // a cent or so; in the box a fifth of them have none, and the rest lie some 19 cents rms from the pitch.
    // @relation(CTN-YIN-020, scope=function)
    TEST(yin_rooms, ARoomTakesResults) {
        const room     box = the_box();
        const findings saw = hear_lines(box, [](std::size_t which) { return sung(sound::saw, which); });
        report("a sung saw, dry", saw.dry);
        report("a sung saw in the box", saw.in_room);
        expect_all_read(saw.dry);
        EXPECT_EQ(saw.dry.counted, k_lines * (k_frames / (k_hop * k_factor) - k_settled));
        EXPECT_EQ(saw.in_room.counted, saw.dry.counted);
        const double lost = percent(saw.in_room.none, saw.in_room.counted);
        EXPECT_GT(lost, 16.0); // 20.1 % measured
        EXPECT_LT(lost, 24.0);
        EXPECT_LT(percent(saw.in_room.high + saw.in_room.low, saw.in_room.pitched()), 1.0); // none measured
        EXPECT_GT(saw.in_room.rms(), 15.0); // 18.7 cents measured, and 1.1 dry
        EXPECT_LT(saw.in_room.rms(), 23.0);
    }

    // A sung vowel: dry, each result has the line's pitch; in the box one in seven of the pitches is
    // another, higher. Each has an aperiodicity under the threshold, as every pitch has, so nothing marks
    // it. Nearly all are a twelfth above, the pitch of the vowel's third partial, which stands 12 to 15
    // dB over its first by the line's mean pitch; and the more it does, the more of the line reads high,
    // from one pitch in thirty to one in four.
    // @relation(CTN-YIN-021, scope=function)
    TEST(yin_rooms, AVowelInARoomReadsHigh) {
        const room     box   = the_box();
        const findings vowel = hear_lines(box, [](std::size_t which) { return sung(sound::vowel, which); });
        report("a sung vowel, dry", vowel.dry);
        report("a sung vowel in the box", vowel.in_room);
        const tally&          wet = vowel.in_room;
        std::array<double, 3> third{};
        std::array<double, 3> high{};
        for (std::size_t which = 0; which < k_lines; ++which) {
            third[which] = third_partial(vowel.mean[which]);
            high[which]  = percent(vowel.each[which].high, vowel.each[which].pitched());
        }
        std::printf(
            "[ measured ] rooms: a sung vowel in the box: by the line, the third partial %.1f, %.1f and %.1f dB "
            "over the first, %.1f, %.1f and %.1f %% of the pitches read high; %lu of the %lu high are within "
            "100 cents of a twelfth above; the largest aperiodicity of one is %.4f\n",
            third[0], third[1], third[2], high[0], high[1], high[2], count_of(wet.twelfth), count_of(wet.high),
            static_cast<double>(wet.marked));
        expect_all_read(vowel.dry);
        const double all = percent(wet.high, wet.pitched());
        EXPECT_GT(all, 10.0); // 14.7 % measured
        EXPECT_LT(all, 20.0);
        EXPECT_LT(percent(wet.low, wet.pitched()), 1.0); // 0.1 % measured
        EXPECT_LT(wet.marked, k_paper);
        EXPECT_GT(10 * wet.twelfth, 9 * wet.high); // 342 of 348 measured
        // 15.4, 13.6 and 11.9 dB, and 26.2, 13.5 and 3.1 % measured.
        EXPECT_TRUE(third[0] > third[1] && third[1] > third[2]);
        EXPECT_TRUE(high[0] > high[1] && high[1] > high[2]);
    }

    // A line of a saw's notes, the results whose window and period lie in one note: dry, each has the
    // note's pitch; in the box one in thirty of the pitches is another, lower.
    // @relation(CTN-YIN-022, scope=function)
    TEST(yin_rooms, ALineInARoomReadsLow) {
        const room     box = the_box();
        const findings saw = hear_lines(box, [](std::size_t which) { return notes(sound::saw, which); });
        report("a line of a saw's notes, dry", saw.dry);
        report("a line of a saw's notes in the box", saw.in_room);
        expect_all_read(saw.dry);
        // The results that span two notes are passed over: about one in eight.
        EXPECT_LT(saw.dry.counted, k_lines * (k_frames / (k_hop * k_factor) - k_settled));
        const tally& wet = saw.in_room;
        const double low = percent(wet.low, wet.pitched());
        EXPECT_GT(low, 2.0); // 3.6 % measured
        EXPECT_LT(low, 6.0);
        EXPECT_LT(percent(wet.high, wet.pitched()), 1.0); // none measured
    }

    // The threshold raised from 0.1 to 0.2 in the box: the sung saw loses an eighth of the results it
    // lost, and the sung vowel reads high more than twice as often. At that threshold the vowel reads
    // high dry too, one pitch in three, so that much is the threshold's and not the room's.
    // @relation(CTN-YIN-020, scope=function)
    TEST(yin_rooms, ARaisedThresholdInARoom) {
        const room     box   = the_box();
        const findings saw   = hear_lines(box, [](std::size_t which) { return sung(sound::saw, which); });
        const findings vowel = hear_lines(box, [](std::size_t which) { return sung(sound::vowel, which); });
        report("a sung saw in the box, at a threshold of 0.2", saw.raised);
        report("a sung vowel in the box, at a threshold of 0.2", vowel.raised);
        report("a sung saw, dry, at a threshold of 0.2", saw.dry_raised);
        report("a sung vowel, dry, at a threshold of 0.2", vowel.dry_raised);
        const double lost = percent(saw.raised.none, saw.raised.counted);
        EXPECT_GT(lost, 1.0); // 2.6 % measured, and 20.1 % at 0.1
        EXPECT_LT(lost, 5.0);
        EXPECT_LT(4 * saw.raised.none, saw.in_room.none);
        const double high = percent(vowel.raised.high, vowel.raised.pitched());
        EXPECT_GT(high, 29.0); // 36.0 % measured, and 14.7 % at 0.1
        EXPECT_LT(high, 43.0);
        EXPECT_GT(vowel.raised.high, 2 * vowel.in_room.high);
        EXPECT_LT(vowel.raised.marked, k_raised);
        expect_all_read(saw.dry_raised);
        EXPECT_EQ(vowel.dry_raised.none, 0U);
        const double dry = percent(vowel.dry_raised.high, vowel.dry_raised.pitched());
        EXPECT_GT(dry, 26.0); // 33.3 % measured, and none at 0.1
        EXPECT_LT(dry, 40.0);
    }

} // namespace

#endif // !defined(CATENAE_TEST_EMULATED)
