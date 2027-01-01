/// @file yin_main.cpp
/// @brief The pitch detector's rows: the detector alone in noise and on a tone, the chain by 4 that
/// stands ahead of it, and that chain's worst call, in float and from q31 samples, in instructions.
//
// Copyright 2026 Timothy Place
//
// One scenario per binary, chosen at compile time (bare-metal targets have no argv). The detector is
// the usual one, yin<float, 1, 300, 120, 360> (40 Hz, 10 ms and 30 ms at 12 kHz), its design a
// constant with a highest pitch of 0.175 cycles per sample, so no designer runs where a row is
// counted. Each row is 400 calls from rest:
//
//   catinuum_icount_yin_f32             CATINUUM_YIN_ROW=0: the detector alone, analyze() in calls of
//                                       12 frames of white noise: 4,800 frames and 40 results, none
//                                       of them a pitch, so every lag is searched and none taken
//   catinuum_icount_yin_tone_f32        1: the same over a sawtooth of 11/600 of a cycle a frame,
//                                       220 Hz at 12 kHz, a period of 54.5 frames, which it finds
//   catinuum_icount_pitch_f32           2: the chain by 4, sanitize<float, 1> | iir_down_by<float, 1,
//                                       4, economy> | butterworth<float, 1, 2> | tap{detector}, its
//                                       low-pass examples/pitch_tables.h's, in calls of 48 frames
//                                       of white noise at the full rate: 19,200 frames, 4,800 of
//                                       the detector's, 40 results
//   catinuum_icount_callmax_pitch_f32   3: the same chain over noise that comes again every 1,196
//                                       frames, 299 of the detector's input, which it reads as a
//                                       period of 299 frames after many dips: the worst single call
//                                       of the last 160 (QEMU keys only, catenae's scripts/icount.py)
//   catinuum_icount_callmax_pitch_q31   4: row 3 for a host whose samples are q31, the same noise in
//                                       that format, exactly: convert<q31, float, 1> at the chain's
//                                       head where sanitize<float, 1> stands, and the same results
//
// The noise is the generator of the design's counted workload (docs/sketches/yin/yin_main.cpp), a
// linear congruential step whose top 24 bits are a sample within half of full scale, and where it
// comes again its seed is set anew. The first 240 calls fill the window and its lags, 669 frames of
// the detector's; each of the last 160, sixteen hops, stands between tools/probe/call_marker.h's
// markers, in every row. The callmax_ row's count is the worst of them. The other rows are counted
// whole, as the ratchet counts, and under QEMU the plugin's CATENAE_CALL_MAX line gives their sum
// over the 160 too: over 160 times a call's frames it is a frame's count once the window is full,
// the figure the design's section 10 has. Each result's period and aperiodicity go through an
// FNV-1a-64 fold, so the checksum is a bit-exact fingerprint of what the detector read. A row prints
// ok=1 only when it made its 40 results and heard what it is said to hear: in noise no result a
// pitch and each at an aperiodicity under 1, which silence reads as exactly 1; on the tone each of
// the last sixteen results, the ones the counted calls make, within 0.2 of 54.5 frames; in the
// noise that comes again each of those within 0.05 of 299 frames. The chain's output goes to a
// buffer that is static and never cleared, as the design's workload has it, so no counted call
// pays for the harness's own storage.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

#include "call_marker.h"
#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"
#include "catenae/convert.h"
#include "catenae/iir_cascade.h"
#include "catenae/profile.h"
#include "catenae/sample_format.h"
#include "catenae/sanitize.h"
#include "catenae/span.h"
#include "catenae/tap.h"
#include "catinuum/yin.h"
#include "pitch_tables.h"

#ifndef CATINUUM_YIN_ROW
#define CATINUUM_YIN_ROW 0
#endif

#if CATINUUM_YIN_ROW < 0 || CATINUUM_YIN_ROW > 4
#error "CATINUUM_YIN_ROW: 0 to 4"
#endif

extern "C" std::uint64_t catenae_host_counted() noexcept;


namespace {

    constexpr std::uint64_t k_fnv_basis = 14695981039346656037ull;
    constexpr std::uint64_t k_fnv_prime = 1099511628211ull;

    /// The usual detector.
    using detector = catinuum::yin<float, 1, 300, 120, 360>;

    /// Its design with the highest pitch given.
    constexpr detector k_detector = *detector::from_spec(catinuum::yin_spec<float>{}.with_highest(0.175f));

    constexpr bool k_chain = CATINUUM_YIN_ROW >= 2; ///< the chain by 4, or the detector alone
    constexpr bool k_tone  = CATINUUM_YIN_ROW == 1; ///< a sawtooth, or noise

    constexpr std::size_t   k_factor  = k_chain ? 4 : 1;    ///< the chain's frames to one of the detector's
    constexpr std::size_t   k_call    = 12 * k_factor;      ///< a call's frames
    constexpr int           k_calls   = 400;                ///< from rest
    constexpr int           k_counted = 160;                ///< the last of them, between markers
    constexpr std::uint32_t k_results = k_calls * 12 / 120; ///< a result every 120 of the detector's frames
    constexpr std::uint32_t k_again   = CATINUUM_YIN_ROW >= 3 ? 1196 : 0; ///< the frames the noise comes again after
    constexpr float         k_step    = 11.0f / 600.0f;                   ///< the sawtooth's cycles a frame

#if CATINUUM_YIN_ROW == 4
    using sample = std::int32_t; ///< a q31 host's, and what its chain begins with
    using head   = catenae::convert<catenae::q31, float, 1>;
#else
    using sample = float;
    using head   = catenae::sanitize<float, 1>;
#endif
    using buffer = std::array<sample, k_call>;

#if CATINUUM_YIN_ROW >= 2
    constexpr auto k_path = head{} | catenae::iir_down_by<float, 1, 4, catenae::economy>{}
                            | catenae::butterworth<float, 1, 2>{example::low_pass_at_0_2} | catenae::tap{k_detector};
    using path_t = decltype(k_path);

    CATENAE_CONSTINIT catenae::memory_of<path_t> s_memory{};
    CATENAE_CONSTINIT std::array<float, 12> s_heard{}; ///< the chain's output, 12 frames a call
#else
    CATENAE_CONSTINIT detector::state s_state{};
#endif

    std::uint32_t s_results = 0; ///< the results folded
    std::uint32_t s_unlike  = 0; ///< those that are not what the row is said to hear


    /// What a row hears: the noise's seed and how many frames it has given, or the sawtooth's phase.
    struct source {
        std::uint32_t seed  = 1;
        std::uint32_t given = 0;
        float         phase = 0.0f;
    };


    /// The next call's frames. A template, so that a row compiles no conversion of another's.
    template <typename Sample>
    void fill(source& from, std::array<Sample, k_call>& in) noexcept {
        constexpr std::uint32_t every = k_again != 0 ? k_again : 1;
        for (Sample& frame : in) {
            if constexpr (k_tone) {
                frame = 0.5f * (from.phase - 0.5f);
                from.phase += k_step;
                from.phase -= from.phase >= 1.0f ? 1.0f : 0.0f;
            }
            else {
                from.seed = k_again != 0 && from.given % every == 0 ? 1u : from.seed;
                ++from.given;
                from.seed = from.seed * 1664525u + 1013904223u;
                if constexpr (std::is_same<Sample, float>::value) {
                    frame = 0.5f * (static_cast<float>(from.seed >> 8u) / 8388608.0f - 1.0f);
                }
                else {
                    frame = (static_cast<Sample>(from.seed >> 8u) - 8388608) * 128; // the same value, exactly
                }
            }
        }
    }


    /// One call: the chain's process(), or the detector's own analyze().
    void run(const buffer& in) noexcept {
#if CATINUUM_YIN_ROW >= 2
        static_cast<void>(k_path.process(s_memory, in, s_heard));
#else
        k_detector.analyze(s_state, catenae::span<const float>(in.data(), in.size()));
#endif
    }


    /// The detector's state, wherever the row keeps it.
    const detector::state& state() noexcept {
#if CATINUUM_YIN_ROW >= 2
        return path_t::stage_state<detector>(s_memory.state);
#else
        return s_state;
#endif
    }


    /// Whether a result is what its row is said to hear. `settled` says that a counted call made it,
    /// the window and its lags full: before that a tone's first results are no pitch yet.
    bool as_said(const catinuum::yin_result<float>& read, bool settled) noexcept {
#if CATINUUM_YIN_ROW == 1
        return !settled || (read.period > 54.3f && read.period < 54.7f);
#elif CATINUUM_YIN_ROW >= 3
        return !settled || (read.period > 298.95f && read.period < 299.05f);
#else
        static_cast<void>(settled);
        return read.period <= 0.0f && read.period >= 0.0f && read.aperiodicity < 1.0f;
#endif
    }


    /// A float's four bytes into the fold, the lowest first.
    std::uint64_t fold(std::uint64_t hash, float value) noexcept {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof bits);
        for (unsigned shift = 0; shift < 32; shift += 8) {
            hash ^= (bits >> shift) & 0xffu;
            hash *= k_fnv_prime;
        }
        return hash;
    }

} // namespace


// The counted region: callgrind's --toggle-collect names it on the host.
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    buffer        in{};
    source        from;
    std::uint64_t hash = k_fnv_basis;
#if CATINUUM_YIN_ROW >= 2
    k_path.reset(s_memory.state);
#endif
    for (int call = 0; call < k_calls; ++call) {
        fill(from, in);
        if (call >= k_calls - k_counted) {
            catenae_call_begin();
            run(in);
            catenae_call_end();
        }
        else {
            run(in);
        }
        if (k_detector.results_ready(state()) != s_results) {
            const catinuum::yin_result<float> read = k_detector.result(state())[0];
            hash                                   = fold(fold(hash, read.period), read.aperiodicity);
            s_unlike += as_said(read, call >= k_calls - k_counted) ? 0u : 1u;
            ++s_results;
        }
    }
    return hash;
}


int main() {
    const std::uint64_t hash = catenae_host_counted();
    const auto          high = static_cast<std::uint32_t>(hash / 4294967296ull);
    const auto          low  = static_cast<std::uint32_t>(hash % 4294967296ull);
    const bool          ok   = s_results == k_results && s_unlike == 0;
    std::printf("CATENAE_ICOUNT_DONE ok=%d checksum=%08" PRIx32 "%08" PRIx32 "\n", ok ? 1 : 0, high, low);
    return 0;
}
