/// @file pitch.cpp
/// @brief A host that learns its rate where it runs and picks pitch.h's chain for it: at five
/// rates, one a factor, a sung-like tone of 220 Hz, then white noise, then silence, in callbacks of
/// 48 frames; where the detector has a new result the host reads it and the level beside it, and
/// prints the period as hertz (guide: Pitch).
//
// Copyright 2026 Timothy Place

#include "pitch.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "catenae/compiler.h"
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

} // namespace


int main() {
#if CATENAE_FLUSH_TO_ZERO
    example::flush_subnormals_on_this_thread(); // the audio thread's, before its first callback (AOU-008)
#endif
    bool ok = true;
    for (const std::uint32_t rate : k_rates) {
        ok = listen(rate) && ok;
    }
    // A rate that none of the five chains serves: the host is told, and runs nothing.
    ok = !listen(16000) && ok;
    std::printf("CATENAE_EXAMPLE_DONE ok=%d\n", ok ? 1 : 0);
    return ok ? 0 : 1;
}
