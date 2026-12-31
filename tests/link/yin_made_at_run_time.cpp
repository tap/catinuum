/// @file yin_made_at_run_time.cpp
/// @brief An image of a float pitch detector whose design is made at run time, for the link gate.
//
// Copyright 2026 Timothy Place
//
// Built on the Cortex-M legs and read by catenae's scripts/link_gate.py (tests/CMakeLists.txt), which
// refuses a routine of software double or a function of the maths library among the symbols the
// linker kept. The spec's number comes through a volatile, so the designer runs where the image
// does and not in the compiler, and the detector's whole path is linked: the sums at every lag, a
// hop's end and its search. The image is linked and read, not run, and prints nothing, since a
// formatted print links software double of its own. Built a second time with the sample type a
// double, it is the gate's proof: where double is software that image is refused, so the gate
// reads the detector's path where it is.
// @relation(CTN-YIN-002, CTN-YIN-018, scope=line)

#include <array>
#include <cstddef>

#include "catenae/span.h"
#include "catinuum/yin.h"

#ifndef CATINUUM_GATE_SAMPLE
#define CATINUUM_GATE_SAMPLE float
#endif

namespace {

    /// The image's sample type: float, and double in the gate's proof.
    using sample = CATINUUM_GATE_SAMPLE;

    /// The usual detector: 40 Hz, 10 ms and 30 ms at 12 kHz.
    using detector = catinuum::yin<sample, 1, 300, 120, 360>;

    /// Four hops of frames: the fourth hop's end searches a window that is full.
    constexpr std::size_t k_frames = 480;

    detector::state g_state;
    volatile sample g_highest = sample{7} / sample{40}; // 0.175 cycles per sample

} // namespace


int main() {
    const auto made = detector::from_spec(catinuum::yin_spec<sample>{}.with_highest(g_highest));
    if (!made) {
        return 1;
    }
    std::array<sample, k_frames> x{};
    sample                       phase = sample{0};
    for (sample& frame : x) { // a sawtooth whose period is 77 frames
        frame = phase - sample{1} / sample{2};
        phase += sample{1} / sample{77};
        phase -= phase >= sample{1} ? sample{1} : sample{0};
    }
    made->analyze(g_state, catenae::span<const sample>(x.data(), x.size()));
    return made->results_ready(g_state) == 4 ? 0 : 1;
}
