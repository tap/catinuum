/// @file pitch.h
/// @brief A pitch detector behind the chain that makes a host's rate its own: samples that are not
/// finite taken out, the rate brought near 12 kHz, a low-pass, then a level meter and the detector,
/// each a tap; the chain at its five factors, the same for a host whose samples are fixed point, the
/// factor a rate takes, and a period as hertz (guide: Pitch).
//
// Copyright 2026 Timothy Place
//
// The low-pass is pitch_tables.h's table and the decimator's coefficients are catenae's constants.
// The detector's design is made in a constant expression, in float. Nothing here runs a designer
// where the image runs: an image of these chains links no software double.

#ifndef CATINUUM_EXAMPLES_PITCH_H
#define CATINUUM_EXAMPLES_PITCH_H


#include <cstddef>
#include <cstdint>

#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae/convert.h"
#include "catenae/frequency.h"
#include "catenae/iir_cascade.h"
#include "catenae/profile.h"
#include "catenae/ratio.h"
#include "catenae/rms_meter.h"
#include "catenae/sample_format.h"
#include "catenae/sanitize.h"
#include "catenae/tap.h"
#include "catinuum/yin.h"
#include "pitch_tables.h"

namespace example {

    // ANCHOR: detector
    /// The usual detector: periods to 300 frames, a result every 120 frames over the last 360. At
    /// 12 kHz those are 40 Hz, 10 ms and 30 ms.
    using detector_t = catinuum::yin<float, 1, 300, 120, 360>;

    /// It is designed in cycles per sample of its own input, and learns no rate. The highest pitch
    /// is given, 0.175 cycles per sample, which is 2100 Hz at 12 kHz: with none the search starts
    /// at a period of 2 frames.
    inline constexpr detector_t detector =
        *detector_t::from_spec(catinuum::yin_spec<float>{}.with_highest(catenae::cycles_per_sample(2100.0f, 12000.0f)));

    /// The level beside it: the energy of the frames the detector's window holds, at its hop.
    using level_t = catenae::rms_meter<float, 1, detector_t::hop_frames, detector_t::window_frames>;
    // ANCHOR_END: detector

    static_assert(detector.design().shortest() == 5 && detector.design().longest() == 300);

    // ANCHOR: chain
    /// The chain at a host's rate of `Factor` times the detector's, 2, 3, 4, 8 or 16. `sanitize`
    /// keeps a sample that is not finite out of the recursive filters, where it would stay until a
    /// reset; the decimator brings the rate down, so that the lags are few; the low-pass, at 0.2
    /// cycles per sample of the detector's rate, takes the brightness that is misread. The two
    /// taps pass the audio on and read it: the meter first, then the detector.
    template <std::size_t Factor>
    inline constexpr auto pitch_by =
        catenae::sanitize<float, 1>{} | catenae::iir_down_by<float, 1, Factor, catenae::economy>{}
        | catenae::butterworth<float, 1, 2>{low_pass_at_0_2} | catenae::tap{level_t{}} | catenae::tap{detector};

    template <std::size_t Factor>
    using pitch_by_t = decltype(pitch_by<Factor>);

    static_assert(pitch_by_t<4>::rate_ratio == catenae::ratio{1, 4});
    // One hop and one window for both, so a new result on one is a new result on the other, of
    // the same frames.
    static_assert(level_t::hop_frames == detector_t::hop_frames && level_t::window_frames == detector_t::window_frames);
    // ANCHOR_END: chain

    // ANCHOR: fixed
    /// The chain for a host whose samples are fixed point, `S` its format: q15, q31 or q4_27. The
    /// detector is float's, and nothing after the first stage goes back to the host's audio, so the
    /// samples are made float once, at the head. `convert` stands where `sanitize` did: a fixed-point
    /// sample is always finite.
    template <typename S, std::size_t Factor>
    inline constexpr auto fixed_pitch_by =
        catenae::convert<S, float, 1>{} | catenae::iir_down_by<float, 1, Factor, catenae::economy>{}
        | catenae::butterworth<float, 1, 2>{low_pass_at_0_2} | catenae::tap{level_t{}} | catenae::tap{detector};
    // ANCHOR_END: fixed

    template <typename S, std::size_t Factor>
    using fixed_pitch_by_t = decltype(fixed_pitch_by<S, Factor>);

    static_assert(fixed_pitch_by_t<catenae::q31, 4>::rate_ratio == catenae::ratio{1, 4});

    // ANCHOR: rate
    /// The factor of the chain a host picks when it learns its rate, in hertz: the one that leaves
    /// the detector 10,667 to 12,000 Hz, where its longest period is 35.6 to 40 Hz. 0 for a rate
    /// that none of the five serves: a rate under 22.05 kHz wants a detector of its own.
    constexpr std::size_t factor_at(std::uint32_t rate) noexcept {
        switch (rate) {
        case 22050:
        case 24000:
            return 2;
        case 32000:
            return 3;
        case 44100:
        case 48000:
            return 4;
        case 88200:
        case 96000:
            return 8;
        case 176400:
        case 192000:
            return 16;
        default:
            return 0;
        }
    }


    /// A period as hertz. The period is in frames of the detector's input, `factor` of the host's
    /// each, so the pitch is the host's rate over the two; 0, no pitch, stays 0.
    constexpr float hertz(float period, float rate, std::size_t factor) noexcept {
        return period > 0.0f ? rate / (static_cast<float>(factor) * period) : 0.0f;
    }

    // ANCHOR_END: rate

    // Every rate a chain serves, and two that none does.
    static_assert(factor_at(22050) == 2 && factor_at(24000) == 2 && factor_at(32000) == 3);
    static_assert(factor_at(44100) == 4 && factor_at(48000) == 4 && factor_at(88200) == 8 && factor_at(96000) == 8);
    static_assert(factor_at(176400) == 16 && factor_at(192000) == 16);
    static_assert(factor_at(16000) == 0 && factor_at(22049) == 0);

} // namespace example

#endif // CATINUUM_EXAMPLES_PITCH_H
