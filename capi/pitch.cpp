/// @file pitch.cpp
/// @brief The C ABI's section for notebooks/pitch.ipynb: examples/pitch.h's chain at each of its
/// five factors, with what its detector and its meter hold; the chain by 4 without `sanitize` and
/// without its low-pass; and the detector alone, made from a spec's numbers.
//
// Copyright 2026 Timothy Place

#include "pitch.h"

#include <cstddef>
#include <cstdint>
#include <limits>

#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae/expected.h"
#include "catenae/iir_cascade.h"
#include "catenae/profile.h"
#include "catenae/sanitize.h"
#include "catenae/tap.h"
#include "catinuum/yin.h"
#include "catinuum_c.h"

#define CATENAE_C_PREFIX catinuum_c_
#include "catenae_c_definitions.h"

namespace catenae_c_types {

    namespace pitch {

        /// What an entry reads of the detector in its chain, found by its type: the latest result's
        /// two numbers, and how many results there have been.
        template <typename Chain>
        struct detected {
            using type = Chain;

            /// The period, in frames of the detector's own input; 0 for no pitch.
            static void period(const type& c, const catenae::state_of<type>& st, float* out) noexcept {
                out[0] = latest(c, st).period;
            }

            /// The aperiodicity, on [0, 1].
            static void aperiodicity(const type& c, const catenae::state_of<type>& st, float* out) noexcept {
                out[0] = latest(c, st).aperiodicity;
            }

            /// Results since the reset, a count that wraps: it moves in the call that ends a hop.
            static void results(const type& c, const catenae::state_of<type>& st, std::uint32_t* out) noexcept {
                out[0] = catenae::stage<example::detector_t>(c).results_ready(held(st));
            }

          protected:
            static const example::detector_t::state& held(const catenae::state_of<type>& st) noexcept {
                return type::template stage_state<example::detector_t>(st);
            }

          private:
            static const catinuum::yin_result<float>& latest(const type&                    c,
                                                             const catenae::state_of<type>& st) noexcept {
                return catenae::stage<example::detector_t>(c).result(held(st))[0];
            }
        };

        /// What an entry reads of a chain that holds the meter beside the detector: those, and the
        /// level of the frames the detector's window holds.
        template <typename Chain>
        struct metered : detected<Chain> {
            using type = Chain;

            /// The level, dBFS: minus infinity for silence.
            static void level(const type& c, const catenae::state_of<type>& st, float* out) noexcept {
                const auto& meter = catenae::stage<example::level_t>(c);
                out[0] = example::level_t::dbfs(meter.result(type::template stage_state<example::level_t>(st))[0]);
            }
        };

        /// The chain by 4 without `sanitize`: a sample that is not finite reaches the recursive
        /// filters, and stays.
        inline constexpr auto unsanitized = catenae::iir_down_by<float, 1, 4, catenae::economy>{}
                                            | catenae::butterworth<float, 1, 2>{example::low_pass_at_0_2}
                                            | catenae::tap{example::level_t{}} | catenae::tap{example::detector};

        /// The chain by 4 without its low-pass: the detector hears all the decimator leaves.
        inline constexpr auto unfiltered = catenae::sanitize<float, 1>{}
                                           | catenae::iir_down_by<float, 1, 4, catenae::economy>{}
                                           | catenae::tap{example::level_t{}} | catenae::tap{example::detector};

        /// A number of the caller's in float, an infinity where float does not reach it: a cast
        /// there is undefined. The designer refuses the infinity.
        inline float single(double v) noexcept {
            constexpr double most = static_cast<double>(std::numeric_limits<float>::max());
            constexpr float  past = std::numeric_limits<float>::infinity();
            return v > most ? past : v < -most ? -past : static_cast<float>(v);
        }

        /// The lags a detector of the example's type sums: 0 to its longest period and 9 past it.
        inline constexpr std::size_t lags = 310;
        static_assert(sizeof(example::detector_t::state::curve) == lags * sizeof(float),
                      "catinuum_c: the difference function's lags are the manifest row's count");

    } // namespace pitch

    /// The example's chain at each factor: a host's rate in, the detector's out.
    struct pitch_by_2 : pitch::metered<example::pitch_by_t<2>> {
        static type shipped() noexcept {
            return example::pitch_by<2>;
        }
    };

    struct pitch_by_3 : pitch::metered<example::pitch_by_t<3>> {
        static type shipped() noexcept {
            return example::pitch_by<3>;
        }
    };

    struct pitch_by_4 : pitch::metered<example::pitch_by_t<4>> {
        static type shipped() noexcept {
            return example::pitch_by<4>;
        }
    };

    struct pitch_by_8 : pitch::metered<example::pitch_by_t<8>> {
        static type shipped() noexcept {
            return example::pitch_by<8>;
        }
    };

    struct pitch_by_16 : pitch::metered<example::pitch_by_t<16>> {
        static type shipped() noexcept {
            return example::pitch_by<16>;
        }
    };

    struct pitch_unsanitized : pitch::metered<decltype(pitch::unsanitized)> {
        static type shipped() noexcept {
            return pitch::unsanitized;
        }
    };

    struct pitch_unfiltered : pitch::metered<decltype(pitch::unfiltered)> {
        static type shipped() noexcept {
            return pitch::unfiltered;
        }
    };

    /// The detector alone in a tap, at its own rate: the example's until one is made.
    struct detector : pitch::detected<decltype(catenae::chain(catenae::tap{example::detector}))> {
        static type shipped() noexcept {
            return catenae::chain(catenae::tap{example::detector});
        }

        /// The detector of a spec's numbers, pitches in cycles per sample of its input, or the
        /// designer's status.
        static catenae::expected<type, catenae::status> make(double lowest, double highest, double threshold) noexcept {
            const auto made = example::detector_t::from_spec(catinuum::yin_spec<float>{}
                                                                 .with_lowest(pitch::single(lowest))
                                                                 .with_highest(pitch::single(highest))
                                                                 .with_threshold(pitch::single(threshold)));
            if (!made) {
                return catenae::unexpected(made.error());
            }
            return catenae::chain(catenae::tap{*made});
        }

        /// The lags its design searches, in frames: the shortest, then the longest.
        static void lags(const type& c, const catenae::state_of<type>&, std::uint32_t* out) noexcept {
            const auto& design = catenae::stage<example::detector_t>(c).design();
            out[0]             = design.shortest();
            out[1]             = design.longest();
        }

        /// The difference function the latest result was read from, at lags 0 to 309: at each the
        /// sum over the window of the square of a frame less the frame that many before it, 0 at
        /// lag 0. All zeros before the first result.
        static void difference(const type&, const catenae::state_of<type>& st, float* out) noexcept {
            const auto& curve = held(st).curve;
            for (std::size_t k = 0; k < pitch::lags; ++k) {
                out[k] = curve[k];
            }
        }
    };

} // namespace catenae_c_types


CATENAE_C_DEFINE_SECTION(CATINUUM_C_PITCH)
