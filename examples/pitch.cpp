/// @file pitch.cpp
/// @brief A host that learns its rate where it runs and picks pitch.h's chain for it: at five
/// rates, one a factor, a sung-like tone of 220 Hz, then white noise, then silence, in callbacks of
/// 48 frames; where the detector has a new result the host reads it and the level beside it, and
/// prints the period as hertz; and the tone again as a host whose samples are q31 has it. Before them, what one would
/// write first, over the same tone at 48 kHz: the lag where a window's difference function is least (guide: Pitch).
//
// Copyright 2026 Timothy Place

#include "pitch.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>

#include "catenae/compiler.h"
#include "catenae/convert.h"
#include "catenae/sample_format.h"
#include "flush_to_zero.h"

namespace {

    // ANCHOR: callback
    /// A callback's frames: whole groups of every factor, 24, 16, 12, 6 or 3 frames of the
    /// detector's, so each buffer is an array whose size the compiler checks. No call passes the
    /// detector more than its hop, so the host sees every result.
    constexpr std::size_t k_callback = 48;
    using buffer                     = std::array<float, k_callback>;

    /// The chain's memory at each factor, static: a host built for one rate keeps one.
    template <std::size_t Factor>
    CATENAE_CONSTINIT catenae::memory_of<example::pitch_by_t<Factor>> s_memory{};

    /// What the host reads after a callback: how many results there have been, and the latest.
    struct heard {
        std::uint32_t               results; ///< since the reset
        catinuum::yin_result<float> pitch;   ///< the detector's: a period and an aperiodicity
        float                       energy;  ///< the meter's: the window's sum of squares
    };


    /// One callback through the chain by `Factor`, and what its two analyzers then hold. The chain
    /// writes the detector's input, which this host ignores.
    template <std::size_t Factor>
    heard callback(const buffer& in) noexcept {
        using chain_t                                 = example::pitch_by_t<Factor>;
        const auto&                            chain  = example::pitch_by<Factor>;
        auto&                                  memory = s_memory<Factor>;
        std::array<float, k_callback / Factor> decimated{};
        static_cast<void>(chain.process(memory, in, decimated));
        const auto& detector = catenae::stage<example::detector_t>(chain);
        const auto& meter    = catenae::stage<example::level_t>(chain);
        const auto& pitch    = chain_t::template stage_state<example::detector_t>(memory.state);
        const auto& level    = chain_t::template stage_state<example::level_t>(memory.state);
        return {detector.results_ready(pitch), detector.result(pitch)[0], meter.result(level)[0]};
    }

    // ANCHOR_END: callback

    /// The chain's reset, before the first callback.
    template <std::size_t Factor>
    void reset() noexcept {
        example::pitch_by<Factor>.reset(s_memory<Factor>.state);
    }

    // ANCHOR: pick
    /// What a host keeps of the chain it picked: its factor, 0 for none, and its two calls.
    struct picked {
        std::size_t factor;
        void (*reset)() noexcept;
        heard (*callback)(const buffer&) noexcept;
    };

    template <std::size_t Factor>
    constexpr picked k_chain{Factor, &reset<Factor>, &callback<Factor>};


    /// The chain for a rate, picked once, when the host learns it.
    picked pick(std::uint32_t rate) noexcept {
        switch (example::factor_at(rate)) {
        case 2:
            return k_chain<2>;
        case 3:
            return k_chain<3>;
        case 4:
            return k_chain<4>;
        case 8:
            return k_chain<8>;
        case 16:
            return k_chain<16>;
        default:
            return {0, nullptr, nullptr};
        }
    }

    // ANCHOR_END: pick

    constexpr float k_pitch = 220.0f; ///< the tone's pitch, in hertz
    constexpr float k_level = -19.5f; ///< its level at the detector, in dBFS, within a decibel

    /// The fewest results of a sound that are judged: a tenth of a second holds nine or ten hops.
    constexpr std::size_t k_least_judged = 8;

    /// The rates the program's host is given, one a factor.
    constexpr std::array<std::uint32_t, 5> k_rates{24000, 32000, 48000, 96000, 192000};

    /// What the program plays, a stretch of each in turn.
    constexpr std::array<const char*, 3> k_sounds{"a tone of 220 Hz", "white noise", "silence"};

    /// A partial of the tone: a point that turns by its angle every frame, whose height is heard.
    struct partial {
        float cosine; ///< the turn's
        float sine;
        float across; ///< the point
        float up;
    };

    /// What plays: the tone's eight partials and the noise's seed.
    struct source {
        std::array<partial, 8> tone;
        std::uint32_t          seed;
    };


    /// The source at a rate: a sung-like tone, partial h at 1/h of the first's eighth of full
    /// scale, the highest at 1760 Hz, under the chain's low-pass.
    source source_at(float rate) noexcept {
        source made{};
        for (std::size_t h = 0; h < made.tone.size(); ++h) {
            const auto  number = static_cast<float>(h + 1);
            const float turn   = 6.2831853f * number * k_pitch / rate;
            made.tone[h]       = {std::cos(turn), std::sin(turn), 0.125f / number, 0.0f};
        }
        made.seed = 1;
        return made;
    }


    /// The next callback's frames of a sound: the tone, white noise within half of full scale, or
    /// silence.
    void fill(source& from, std::size_t sound, buffer& in) noexcept {
        for (float& frame : in) {
            frame = 0.0f;
            if (sound == 0) {
                for (partial& p : from.tone) {
                    const float across = p.across * p.cosine - p.up * p.sine;
                    p.up               = p.across * p.sine + p.up * p.cosine;
                    p.across           = across;
                    frame += p.up;
                }
            }
            else if (sound == 1) {
                from.seed = from.seed * 1664525u + 1013904223u;
                frame     = 0.5f * (static_cast<float>(from.seed >> 8u) / 8388608.0f - 1.0f);
            }
        }
    }


    // ANCHOR: naive
    /// What one would write first, at a host's 48 kHz: the detector's window there, 30 ms, set
    /// against itself at every lag from 23 frames to 1200, 2087 Hz down to 40 Hz, in one call.
    constexpr std::size_t k_naive_window   = 1440;
    constexpr std::size_t k_naive_shortest = 23;
    constexpr std::size_t k_naive_longest  = 1200;
    using naive_past                       = std::array<float, k_naive_longest + k_naive_window>;

    /// What it reads, and the work it took.
    struct naive_reading {
        std::size_t   lag;   ///< where the difference function is least, in frames
        std::uint32_t terms; ///< the squares summed
    };


    /// The lag at which the last `k_naive_window` frames differ least from the frames that lag
    /// before them, by the sum of the squares of the differences.
    naive_reading naive_period(const naive_past& past) noexcept {
        naive_reading reading{0, 0};
        float         least = std::numeric_limits<float>::max();
        for (std::size_t lag = k_naive_shortest; lag <= k_naive_longest; ++lag) {
            float difference = 0.0f;
            for (std::size_t at = k_naive_longest; at < past.size(); ++at) {
                const float step = past[at] - past[at - lag];
                difference += step * step;
                ++reading.terms;
            }
            if (difference < least) {
                least       = difference;
                reading.lag = lag;
            }
        }
        return reading;
    }

    // ANCHOR_END: naive

    /// The frames the naive reading is given: static, 10,560 bytes.
    CATENAE_CONSTINIT naive_past s_past{};

    /// The naive reading's host rate, in hertz, and the lag it takes of the program's tone there:
    /// five periods of 218.18 frames, which fit whole lags better than one does.
    constexpr std::uint32_t k_naive_rate = 48000;
    constexpr std::size_t   k_naive_lag  = 1091;


    /// The naive reading of the tone, printed: whether it is the fifth of the pitch.
    bool first_attempt() noexcept {
        source from = source_at(static_cast<float>(k_naive_rate));
        buffer in{};
        for (std::size_t at = 0; at < s_past.size(); at += in.size()) {
            fill(from, 0, in);
            for (std::size_t frame = 0; frame < in.size(); ++frame) {
                s_past[at + frame] = in[frame];
            }
        }
        const naive_reading reading = naive_period(s_past);
        const auto          pitch   = static_cast<double>(k_naive_rate) / static_cast<double>(reading.lag);
        std::printf(
            "the least difference, at %lu Hz: a tone of 220 Hz at a lag of %lu frames, %.1f Hz, after %lu terms\n",
            static_cast<unsigned long>(k_naive_rate), static_cast<unsigned long>(reading.lag), pitch,
            static_cast<unsigned long>(reading.terms));
        return reading.lag == k_naive_lag;
    }


    /// Whether a result and the level beside it are what their sound should read: the tone within a
    /// tenth of a hertz of its pitch and a decibel of its level, noise and silence with no pitch, and
    /// silence at an aperiodicity of 1 and no energy.
    bool as_played(const heard& now, std::size_t sound, float rate, std::size_t factor) noexcept {
        const float pitch = example::hertz(now.pitch.period, rate, factor);
        if (sound == 0) {
            const float level = example::level_t::dbfs(now.energy);
            return pitch > k_pitch - 0.1f && pitch < k_pitch + 0.1f && level > k_level - 1.0f && level < k_level + 1.0f;
        }
        return pitch <= 0.0f && (sound == 1 || (now.pitch.aperiodicity >= 1.0f && now.energy <= 0.0f));
    }


    // ANCHOR: host
    /// A host at one rate: each sound for a fifth of a second, its last result printed. The results
    /// of a sound's second half are judged, where the frames each rests on are all that sound's.
    bool listen(std::uint32_t rate) noexcept {
        const picked chain = pick(rate);
        if (chain.factor == 0) {
            std::printf("%6lu Hz: no chain\n", static_cast<unsigned long>(rate));
            return false;
        }
        const auto        hz    = static_cast<float>(rate);
        const std::size_t calls = rate / 5 / k_callback;
        bool              ok    = true;
        source            from  = source_at(hz);
        buffer            in{};
        heard             last{};
        chain.reset();
        std::printf("%6lu Hz, by %lu:\n", static_cast<unsigned long>(rate), static_cast<unsigned long>(chain.factor));
        for (std::size_t sound = 0; sound < k_sounds.size(); ++sound) {
            std::size_t judged = 0;
            for (std::size_t call = 0; call < calls; ++call) {
                fill(from, sound, in);
                const heard now = chain.callback(in);
                if (now.results != last.results && call >= calls / 2) {
                    ok = ok && as_played(now, sound, hz, chain.factor);
                    ++judged;
                }
                last = now;
            }
            ok               = ok && judged >= k_least_judged;
            const auto pitch = static_cast<double>(example::hertz(last.pitch.period, hz, chain.factor));
            const auto depth = static_cast<double>(last.pitch.aperiodicity);
            const auto level = static_cast<double>(example::level_t::dbfs(last.energy));
            if (pitch > 0.0) {
                std::printf("  %-16s  %7.2f Hz, aperiodicity %.3f, %6.1f dBFS\n", k_sounds[sound], pitch, depth, level);
            }
            else {
                std::printf("  %-16s  no pitch,   aperiodicity %.3f, %6.1f dBFS\n", k_sounds[sound], depth, level);
            }
        }
        return ok;
    }

    // ANCHOR_END: host

    // ANCHOR: design
    /// A design for a voice, 80 to 1000 Hz, made where a host learns its rate and set between
    /// calls. The chain is the host's own copy of the chain by 4: a constant's design does not
    /// change. The designer works in float and can refuse, so its status is read first.
    template <typename Chain>
    bool for_a_voice(Chain& chain, float rate) noexcept {
        const float at   = rate / 4.0f; // the detector's rate, in hertz
        const auto  spec = catinuum::yin_spec<float>{}
                              .with_lowest(catenae::cycles_per_sample(80.0f, at))
                              .with_highest(catenae::cycles_per_sample(1000.0f, at));
        const auto design = example::detector_t::design_type::from_spec(spec);
        if (!design) {
            return false;
        }
        catenae::apply_design<example::detector_t>(chain, *design);
        return true;
    }

    // ANCHOR_END: design

    /// The tone at 48 kHz through a host's own copy of the chain by 4, a tenth of a second under the
    /// example's design and a tenth under the voice's: whether the new design searches lags 12 to
    /// 150 and every result after it is still the tone's pitch.
    bool redesigned() noexcept {
        constexpr float                   rate   = 48000.0f;
        constexpr std::size_t             calls  = 100;
        auto                              chain  = example::pitch_by<4>;
        auto&                             memory = s_memory<4>;
        source                            from   = source_at(rate);
        buffer                            in{};
        std::array<float, k_callback / 4> decimated{};
        bool                              ok      = true;
        std::uint32_t                     results = 0;
        std::size_t                       judged  = 0;
        float                             period  = 0.0f;
        chain.reset(memory.state);
        for (std::size_t call = 0; call < 2 * calls; ++call) {
            if (call == calls) {
                ok = for_a_voice(chain, rate);
            }
            fill(from, 0, in);
            static_cast<void>(chain.process(memory, in, decimated));
            const auto& detector = catenae::stage<example::detector_t>(chain);
            const auto& pitch    = example::pitch_by_t<4>::stage_state<example::detector_t>(memory.state);
            if (detector.results_ready(pitch) != results && call >= calls) {
                period = detector.result(pitch)[0].period;
                ok     = ok && example::hertz(period, rate, 4) > k_pitch - 0.1f
                     && example::hertz(period, rate, 4) < k_pitch + 0.1f;
                ++judged;
            }
            results = detector.results_ready(pitch);
        }
        const auto&         design   = catenae::stage<example::detector_t>(chain).design();
        const std::uint32_t shortest = design.shortest();
        const std::uint32_t longest  = design.longest();
        std::printf("a design for 80 to 1000 Hz, set between calls: lags %lu to %lu, the tone %.2f Hz\n",
                    static_cast<unsigned long>(shortest), static_cast<unsigned long>(longest),
                    static_cast<double>(example::hertz(period, rate, 4)));
        return ok && judged >= k_least_judged && shortest == 12 && longest == 150;
    }


    // ANCHOR: q31
    /// A host whose samples are q31, at 48 kHz: a buffer of them goes to the chain as it is.
    using q31_chain  = example::fixed_pitch_by_t<catenae::q31, 4>;
    using q31_buffer = std::array<std::int32_t, k_callback>;
    CATENAE_CONSTINIT catenae::memory_of<q31_chain> s_q31_memory{};


    /// One callback, and what the detector then holds.
    catinuum::yin_result<float> q31_callback(const q31_buffer& in) noexcept {
        const auto&                       chain = example::fixed_pitch_by<catenae::q31, 4>;
        std::array<float, k_callback / 4> decimated{};
        static_cast<void>(chain.process(s_q31_memory, in, decimated));
        const auto& pitch = q31_chain::stage_state<example::detector_t>(s_q31_memory.state);
        return catenae::stage<example::detector_t>(chain).result(pitch)[0];
    }

    // ANCHOR_END: q31


    /// The tone as q31 samples for a fifth of a second: whether the last result is its pitch.
    bool listen_q31() noexcept {
        constexpr float             rate = 48000.0f;
        source                      from = source_at(rate);
        buffer                      in{};
        q31_buffer                  samples{};
        catinuum::yin_result<float> last{};
        example::fixed_pitch_by<catenae::q31, 4>.reset(s_q31_memory.state);
        for (std::size_t call = 0; call < 200; ++call) {
            fill(from, 0, in);
            for (std::size_t frame = 0; frame < in.size(); ++frame) {
                samples[frame] = catenae::convert<float, catenae::q31, 1>::value(in[frame]);
            }
            last = q31_callback(samples);
        }
        const float pitch = example::hertz(last.period, rate, 4);
        std::printf("q31 samples at 48000 Hz, by 4: a tone of 220 Hz %.2f Hz, aperiodicity %.3f\n",
                    static_cast<double>(pitch), static_cast<double>(last.aperiodicity));
        return pitch > k_pitch - 0.1f && pitch < k_pitch + 0.1f;
    }

} // namespace


int main() {
#if CATENAE_FLUSH_TO_ZERO
    example::flush_subnormals_on_this_thread(); // the audio thread's, before its first callback (AOU-008)
#endif
    bool ok = first_attempt();
    for (const std::uint32_t rate : k_rates) {
        ok = listen(rate) && ok;
    }
    // A rate that none of the five chains serves: the host is told, and runs nothing.
    ok = !listen(16000) && ok;
    ok = redesigned() && ok;
    ok = listen_q31() && ok;
    std::printf("CATENAE_EXAMPLE_DONE ok=%d\n", ok ? 1 : 0);
    return ok ? 0 : 1;
}
