/// @file yin_probe.cpp
/// @brief The pitch detector's memory, start-up and stack, and the link-stage gate's image of it:
/// the chain by 4 that stands ahead of the usual detector, in float, the detector's design made
/// where the image runs.
//
// Copyright 2026 Timothy Place
//
// The chain is sanitize<float, 1> | iir_down_by<float, 1, 4, economy> | butterworth<float, 1, 2> |
// tap{yin<float, 1, 300, 120, 360>}: a host at 48 kHz, the detector at 12 kHz. Built twice
// (bench/CMakeLists.txt; catenae's scripts/ceilings.py measures both): the size probe, whose .data
// holds the chain, since a design is set into it, and whose .bss holds its state and its workspace,
// and the stack probe, the painted high-water of each call. The calls are workshop.toml's:
//
//   reset     the chain's reset, once before the first callback
//   design    the detector's design from a spec whose highest pitch comes through a volatile, so
//             the designer runs where the image does and not in the compiler, set into the chain
//   process   one call of 48 frames at the full rate, 12 of the detector's; the stack probe
//             measures the call that ends a hop over a sawtooth whose window is full, which
//             searches the lags, takes a dip and reads its period
//
// The low-pass is examples/pitch_tables.h's table and the decimator's coefficients are catenae's
// constants, so the designer the image links is the detector's own, which works in float alone: the
// gate (catenae's scripts/link_gate.py, link_gate.YinImageHasNoSoftwareDouble) finds no routine of
// software double and no double function of the maths library in the chain, CTN-YIN-018 over the
// chain where tests/link/yin_made_at_run_time.cpp holds it over the detector alone.
//
// Built a third time with CATINUUM_PROBE_LOW_PASS_AT_RUN_TIME, design also makes the low-pass where
// the image runs, by catenae's designer, which works in double: the image the gate must refuse
// where double is software (link_gate.ALowPassMadeAtRunTimeLinksSoftwareDouble), its proof on this
// tree and the reason the table exists. No ceiling reads that image.

#include <array>
#include <cstddef>
#include <type_traits>

#include "call_marker.h"
#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"
#include "catenae/iir_cascade.h"
#include "catenae/profile.h"
#include "catenae/sanitize.h"
#include "catenae/tap.h"
#include "catinuum/yin.h"
#include "pitch_tables.h"

#if CATENAE_PROBE_STACK
#include <cstdio>

#include "stack_meter.h"
#endif

namespace catinuum_probe {

    /// The usual detector: 40 Hz, 10 ms and 30 ms at 12 kHz.
    using detector = catinuum::yin<float, 1, 300, 120, 360>;

    /// A callback's buffers, fixed extents: 48 frames at the full rate, and the 12 they become.
    using buffer_in  = std::array<float, 48>;
    using buffer_out = std::array<float, 12>;

    /// The chain, with the detector of `yin_spec<float>{}` until `probe_design()` sets another.
    constexpr auto pitch_at_rest = catenae::sanitize<float, 1>{} | catenae::iir_down_by<float, 1, 4, catenae::economy>{}
                                   | catenae::butterworth<float, 1, 2>{example::low_pass_at_0_2}
                                   | catenae::tap{*detector::from_spec(catinuum::yin_spec<float>{})};
    using pitch_t = decltype(pitch_at_rest);

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept;
    CATENAE_PROBE_NOINLINE bool probe_design() noexcept;
    CATENAE_PROBE_NOINLINE void probe_process(const buffer_in& in, buffer_out& out) noexcept;

    namespace {

        // The chain a design is set into, and its state and workspace: plain storage.
        CATENAE_CONSTINIT std::remove_const_t<pitch_t> s_pitch = pitch_at_rest;
        CATENAE_CONSTINIT catenae::memory_of<pitch_t> s_memory{};

        // 0.175 cycles per sample, 2.1 kHz at 12 kHz: read where the image runs.
        volatile float g_highest = 7.0f / 40.0f;

#if defined(CATINUUM_PROBE_LOW_PASS_AT_RUN_TIME)
        // The low-pass's cutoff, 0.2 cycles per sample of the detector's rate, read there too.
        volatile double g_cutoff = 0.2;

        /// The gate's proof: the low-pass by catenae's designer, into the chain.
        bool low_pass_made() noexcept {
            const auto made =
                catenae::butterworth_design<float, 2>::from_spec(catenae::butterworth_spec{}.with_cutoff(g_cutoff));
            if (made) {
                catenae::apply_design<catenae::butterworth<float, 1, 2>>(s_pitch, *made);
            }
            return made.has_value();
        }
#endif

#if CATENAE_PROBE_STACK
        /// The stack probe's own check: the detector has made eight results, and the last, which
        /// the measured call made, is the sawtooth's period, between 54 and 55 frames.
        bool heard_the_sawtooth() noexcept {
            const detector& heard  = catenae::stage<detector>(s_pitch).analyzer();
            const auto&     state  = pitch_t::stage_state<detector>(s_memory.state);
            const float     period = heard.result(state)[0].period;
            return heard.results_ready(state) == 8 && period > 54.0f && period < 55.0f;
        }
#endif

    } // namespace

    // Once, before the first callback.
    CATENAE_PROBE_NOINLINE void probe_reset() noexcept {
        s_pitch.reset(s_memory.state);
    }

    // Between calls: the detector's designer, in float, and the design into the chain's tap.
    CATENAE_PROBE_NOINLINE bool probe_design() noexcept {
        const auto made = detector::design_type::from_spec(catinuum::yin_spec<float>{}.with_highest(g_highest));
        if (made) {
            catenae::apply_design<detector>(s_pitch, *made);
        }
#if defined(CATINUUM_PROBE_LOW_PASS_AT_RUN_TIME)
        return low_pass_made() && made.has_value();
#else
        return made.has_value();
#endif
    }

    // One call: 48 frames at the full rate in, 12 at the detector's out.
    CATENAE_PROBE_NOINLINE void probe_process(const buffer_in& in, buffer_out& out) noexcept {
        static_cast<void>(s_pitch.process(s_memory, in, out));
    }

} // namespace catinuum_probe


namespace {

    /// The next call's frames of a sawtooth of 220 Hz at the detector's 12 kHz, within a quarter of
    /// full scale.
    void sawtooth(float& phase, catinuum_probe::buffer_in& in) noexcept {
        for (float& frame : in) {
            frame = 0.5f * (phase - 0.5f);
            phase += 11.0f / 2400.0f;
            phase -= phase >= 1.0f ? 1.0f : 0.0f;
        }
    }

} // namespace


int main() {
    catinuum_probe::buffer_in  in{};
    catinuum_probe::buffer_out out{};
    float                      phase = 0.0f;
#if CATENAE_PROBE_STACK
    const std::size_t reset    = catenae_probe::high_water([] { catinuum_probe::probe_reset(); });
    bool              designed = false;
    const std::size_t design   = catenae_probe::high_water([&designed] { designed = catinuum_probe::probe_design(); });
    // 79 calls, 948 of the detector's frames: seven hops, and 108 frames into the eighth, whose
    // window and lags are full. The 80th ends that hop.
    for (int call = 0; call < 79; ++call) {
        sawtooth(phase, in);
        catinuum_probe::probe_process(in, out);
    }
    sawtooth(phase, in);
    const std::size_t process = catenae_probe::high_water([&in, &out] { catinuum_probe::probe_process(in, out); });
    std::printf("CATENAE_STACK reset %lu\n", static_cast<unsigned long>(reset));
    std::printf("CATENAE_STACK design %lu\n", static_cast<unsigned long>(design));
    std::printf("CATENAE_STACK process %lu\n", static_cast<unsigned long>(process));
    const std::size_t state     = sizeof(catenae::state_of<catinuum_probe::pitch_t>);
    const std::size_t workspace = sizeof(catenae::workspace_of<catinuum_probe::pitch_t>);
    std::printf("CATENAE_SIZEOF state %lu\n", static_cast<unsigned long>(state));
    std::printf("CATENAE_SIZEOF workspace %lu\n", static_cast<unsigned long>(workspace));
    const bool ok = reset < catenae_probe::paint_bytes && design < catenae_probe::paint_bytes
                    && process < catenae_probe::paint_bytes && designed && catinuum_probe::heard_the_sawtooth();
    std::printf("CATENAE_PROBE_DONE ok=%d\n", ok ? 1 : 0);
#else
    catinuum_probe::probe_reset();
    static_cast<void>(catinuum_probe::probe_design());
    sawtooth(phase, in);
    catinuum_probe::probe_process(in, out);
#endif
    return 0;
}
