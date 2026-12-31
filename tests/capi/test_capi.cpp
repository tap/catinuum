/// @file test_capi.cpp
/// @brief catinuum's C ABI battery: its capacities, its counts and exports, its build, that each
/// entry is its chain bit for bit and reads what its analyzers hold, the chain by 4 without a part,
/// the detector alone as it ships and made from numbers, with the lags it searches, storage and
/// buffers that are refused, and every entry run from the configuration it ships. The machinery is
/// catenae's, and its requirements are catenae's C ABI's, here over catinuum's manifest.
//
// Copyright 2026 Timothy Place

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae/config.h"
#include "catenae/expected.h"
#include "catenae/frequency.h"
#include "catenae/iir_cascade.h"
#include "catenae/profile.h"
#include "catenae/sanitize.h"
#include "catenae/tap.h"
#include "catinuum/yin.h"
#include "catinuum_c.h"
#include "pitch.h"

namespace {

#define CATINUUM_C_TEST_STRINGIFY2(x) #x
#define CATINUUM_C_TEST_STRINGIFY(x) CATINUUM_C_TEST_STRINGIFY2(x)

    /// Storage of `size` bytes at `align`, or one byte past it.
    class storage {
      public:
        storage(std::size_t size, std::size_t align, bool misaligned = false)
        : m_bytes(size + align + 1) {
            auto at = reinterpret_cast<std::uintptr_t>(m_bytes.data());
            at      = (at + align - 1) / align * align + (misaligned ? 1u : 0u);
            m_at    = m_bytes.data() + (at - reinterpret_cast<std::uintptr_t>(m_bytes.data()));
        }

        void* get() noexcept {
            return m_at;
        }

      private:
        std::vector<unsigned char> m_bytes;
        unsigned char*             m_at = nullptr;
    };

    /// The thread flushing subnormals as the build states, and as it was again when the scope ends.
    struct flushing_as_built {
        int was = catinuum_c_set_flush_to_zero(CATENAE_FLUSH_TO_ZERO ? 1 : 0);

        flushing_as_built()                                    = default;
        flushing_as_built(const flushing_as_built&)            = delete;
        flushing_as_built& operator=(const flushing_as_built&) = delete;

        ~flushing_as_built() {
            static_cast<void>(catinuum_c_set_flush_to_zero(was));
        }
    };

    // @relation(CAT-CAPI-002, scope=function)
    TEST(capi, EveryEntryFitsItsManifestCapacities) {
        // The capacities are static_asserts where the definitions compile, on every leg that builds
        // them; here each is read back through its layout, and is whole 64-byte lines.
        catenae_c_layout l{};
#define CATINUUM_C_TEST_CHAIN(name, in_type, in_vpf, out_type, out_vpf, ccap, calign, scap, salign, wcap, walign,      \
                              share)                                                                                   \
    catinuum_c_##name##_layout(&l);                                                                                    \
    EXPECT_LE(l.configuration_size, std::size_t{ccap}) << #name;                                                       \
    EXPECT_LE(l.configuration_align, std::size_t{calign}) << #name;                                                    \
    EXPECT_LE(l.state_size, std::size_t{scap}) << #name;                                                               \
    EXPECT_LE(l.state_align, std::size_t{salign}) << #name;                                                            \
    EXPECT_LE(l.workspace_size, std::size_t{wcap}) << #name;                                                           \
    EXPECT_LE(l.workspace_align, std::size_t{walign}) << #name;                                                        \
    EXPECT_EQ(l.report_size, 0u) << #name;                                                                             \
    EXPECT_TRUE((ccap) % 64 == 0 && (scap) % 64 == 0 && (wcap) % 64 == 0) << #name;
        CATINUUM_C_MANIFEST(CATINUUM_C_TEST_CHAIN, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                            CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                            CATENAE_C_SKIP, CATENAE_C_SKIP)
#undef CATINUUM_C_TEST_CHAIN
    }

    /// The manifest's names for every function it exports, and the library's five.
    std::vector<std::string> manifest_names() {
        std::vector<std::string> v = {"catinuum_c_build", "catinuum_c_entries", "catinuum_c_functions",
                                      "catinuum_c_manifest", "catinuum_c_set_flush_to_zero"};
#define CATINUUM_C_NAMES_CHAIN(name, ...)                                                                              \
    for (const char* f : {"_layout", "_configuration_copy", "_init", "_outputs_for", "_process"}) {                    \
        v.push_back(std::string("catinuum_c_" #name) + f);                                                             \
    }
#define CATINUUM_C_NAMES_MAKER(name, maker, params, args) v.push_back("catinuum_c_" #name "_" #maker);
#define CATINUUM_C_NAMES_READER(name, reader, value_type, count) v.push_back("catinuum_c_" #name "_" #reader);
        CATINUUM_C_MANIFEST(CATINUUM_C_NAMES_CHAIN, CATENAE_C_SKIP, CATINUUM_C_NAMES_MAKER, CATENAE_C_SKIP,
                            CATENAE_C_SKIP, CATINUUM_C_NAMES_READER, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                            CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP)
#undef CATINUUM_C_NAMES_CHAIN
#undef CATINUUM_C_NAMES_MAKER
#undef CATINUUM_C_NAMES_READER
        std::sort(v.begin(), v.end());
        return v;
    }

    // @relation(CAT-CAPI-003, scope=function)
    TEST(capi, TheCountsAreTheManifests) {
        const std::vector<std::string> names = manifest_names();
        EXPECT_EQ(catinuum_c_functions(), names.size());
        EXPECT_TRUE(std::adjacent_find(names.begin(), names.end()) == names.end()) << "a name twice";
        std::istringstream lines(catinuum_c_manifest());
        std::string        line;
        std::size_t        entries = 0;
        std::size_t        rows    = 0;
        while (std::getline(lines, line)) {
            ++rows;
            entries += line.rfind("chain ", 0) == 0 ? 1u : 0u;
        }
        EXPECT_EQ(catinuum_c_entries(), entries);
        EXPECT_GT(rows, entries);
    }

    // @relation(CAT-CAPI-003, scope=function)
    TEST(capi, TheExportListIsTheManifests) {
        // capi/exports.txt, the list capi.TheSharedTargetExportsTheManifest holds the library to.
        std::ifstream            file(CATINUUM_C_EXPORTS_FILE);
        std::vector<std::string> listed;
        std::string              line;
        while (std::getline(file, line)) {
            if (!line.empty() && line[0] != '#') {
                listed.push_back(line);
            }
        }
        ASSERT_FALSE(listed.empty()) << CATINUUM_C_EXPORTS_FILE;
        EXPECT_TRUE(std::is_sorted(listed.begin(), listed.end()));
        EXPECT_EQ(listed, manifest_names());
    }

    // @relation(CAT-CAPI-004, scope=function)
    TEST(capi, TheBuildNamesTheLibraryAndCatenaesVersionAndLevel) {
        const std::string build = catinuum_c_build();
        EXPECT_EQ(build.rfind("catinuum on catenae ", 0), 0u) << build;
        EXPECT_NE(build.find(CATINUUM_C_TEST_STRINGIFY(CATENAE_CONFIGURATION)), std::string::npos) << build;
        EXPECT_NE(build.find(CATENAE_FLUSH_TO_ZERO ? " ftz=1" : " ftz=0"), std::string::npos) << build;
    }

    using read_float = catenae_c_status (*)(const void*, std::size_t, const void*, std::size_t, float*, std::size_t);
    using read_count = catenae_c_status (*)(const void*, std::size_t, const void*, std::size_t, std::uint32_t*,
                                            std::size_t);

    /// A chain entry's five functions, and the three readers every entry of the section has.
    struct chain_entry {
        void (*layout)(catenae_c_layout*);
        catenae_c_status (*copy)(void*, std::size_t);
        catenae_c_status (*init)(const void*, std::size_t, void*, std::size_t);
        catenae_c_status (*outputs_for)(const void*, std::size_t, const void*, std::size_t, std::size_t, std::size_t*);
        catenae_c_status (*process)(const void*, std::size_t, void*, std::size_t, void*, std::size_t, const float*,
                                    std::size_t, float*, std::size_t, std::size_t*);
        read_float period;
        read_float aperiodicity;
        read_count results;
    };

#define CATINUUM_C_TEST_ENTRY(name)                                                                                    \
    chain_entry {                                                                                                      \
        catinuum_c_##name##_layout, catinuum_c_##name##_configuration_copy, catinuum_c_##name##_init,                  \
            catinuum_c_##name##_outputs_for, catinuum_c_##name##_process, catinuum_c_##name##_period,                  \
            catinuum_c_##name##_aperiodicity, catinuum_c_##name##_results                                              \
    }

    /// An entry's storage, as its layout sizes it, and its calls over it.
    struct entry_memory {
        chain_entry      e;
        catenae_c_layout l{};
        storage          configuration;
        storage          state;
        storage          workspace;

        explicit entry_memory(const chain_entry& entry)
        : e(entry)
        , l(layout_of(entry))
        , configuration(l.configuration_size, l.configuration_align)
        , state(l.state_size, l.state_align)
        , workspace(l.workspace_size, l.workspace_align) {}

        static catenae_c_layout layout_of(const chain_entry& entry) {
            catenae_c_layout l{};
            entry.layout(&l);
            return l;
        }

        catenae_c_status copy() {
            return e.copy(configuration.get(), l.configuration_size);
        }

        catenae_c_status init() {
            return e.init(configuration.get(), l.configuration_size, state.get(), l.state_size);
        }

        /// One call: the output is exactly what outputs_for promised of it.
        void process(const float* in, std::size_t frames, std::vector<float>& out) {
            std::size_t promised = 0;
            ASSERT_EQ(
                e.outputs_for(configuration.get(), l.configuration_size, state.get(), l.state_size, frames, &promised),
                CATENAE_C_OK);
            out.assign(promised, 0.0f);
            std::size_t written = promised + 1;
            ASSERT_EQ(e.process(configuration.get(), l.configuration_size, state.get(), l.state_size, workspace.get(),
                                l.workspace_size, in, frames, out.data(), out.size(), &written),
                      CATENAE_C_OK);
            ASSERT_EQ(written, promised);
        }

        float read(read_float reader) {
            float value = std::numeric_limits<float>::quiet_NaN();
            EXPECT_EQ(reader(configuration.get(), l.configuration_size, state.get(), l.state_size, &value, 1),
                      CATENAE_C_OK);
            return value;
        }

        std::uint32_t results() {
            std::uint32_t count = 0xFFFFFFFFu;
            EXPECT_EQ(e.results(configuration.get(), l.configuration_size, state.get(), l.state_size, &count, 1),
                      CATENAE_C_OK);
            return count;
        }
    };

    template <typename T>
    bool same_bits(const T& a, const T& b) {
        return std::memcmp(&a, &b, sizeof a) == 0;
    }

    constexpr double k_two_pi = 6.283185307179586;

    /// A tone of 220 Hz in eight partials, partial h at 1/h of an eighth of full scale, at `rate`:
    /// `frames` of it from the tone's start.
    std::vector<float> tone(double rate, std::size_t frames) {
        std::vector<float> x(frames);
        for (std::size_t n = 0; n < frames; ++n) {
            double sum = 0.0;
            for (int h = 1; h <= 8; ++h) {
                sum += 0.125 / h * std::sin(k_two_pi * h * 220.0 * static_cast<double>(n) / rate);
            }
            x[n] = static_cast<float>(sum);
        }
        return x;
    }

    /// White noise within half of full scale, from a seed.
    std::vector<float> noise(std::size_t frames, std::uint32_t seed) {
        std::vector<float> x(frames);
        for (float& v : x) {
            seed = seed * 1664525u + 1013904223u;
            v    = 0.5f * (static_cast<float>(seed >> 8) / 8388608.0f - 1.0f);
        }
        return x;
    }

    /// What an entry was heard to read over a signal.
    struct heard {
        std::vector<float> out;            ///< everything it wrote
        std::uint32_t      results = 0;    ///< at the signal's end
        std::uint32_t      pitched = 0;    ///< calls that brought a result with a pitch
        float              period  = 0.0f; ///< the latest result's
    };

    /// The calls a signal is given in: by 4 a hop of the detector's and less, and one of more than
    /// a hop by 2, by 3 and for the detector alone; a ragged group by 3, a frame alone.
    constexpr std::array<std::size_t, 5> k_calls{48, 64, 7, 480, 1};

    /// The entry and `chain`, run beside it in C++, over `x`: the outputs bit for bit, and after
    /// every call the detector's result and its count as the chain's own detector holds them; where
    /// the chain is `Metered`, the meter's reading too, by `level`.
    template <bool Metered, typename Chain>
    void runs_as(const char* name, const chain_entry& entry, read_float level, const Chain& chain,
                 const std::vector<float>& x, heard& found) {
        SCOPED_TRACE(name);
        const flushing_as_built flushing;
        entry_memory            m(entry);
        ASSERT_EQ(m.copy(), CATENAE_C_OK);
        ASSERT_EQ(m.init(), CATENAE_C_OK);
        auto mem = std::make_unique<catenae::memory_of<Chain>>();
        chain.reset(mem->state);
        const auto&        detector = catenae::stage<example::detector_t>(chain);
        const auto&        held     = Chain::template stage_state<example::detector_t>(mem->state);
        std::vector<float> via_c;
        std::size_t        at   = 0;
        std::size_t        call = 0;
        while (at < x.size()) {
            const std::size_t frames = std::min(k_calls[call % k_calls.size()], x.size() - at);
            ASSERT_NO_FATAL_FAILURE(m.process(x.data() + at, frames, via_c)) << at;
            std::vector<float> direct(chain.outputs_for(mem->state, frames));
            ASSERT_EQ(chain.process(*mem, catenae::span<const float>(x.data() + at, frames), direct), direct.size());
            ASSERT_EQ(via_c.size(), direct.size()) << at;
            ASSERT_TRUE(via_c.empty() || std::memcmp(via_c.data(), direct.data(), via_c.size() * sizeof(float)) == 0)
                << at;
            const auto&         result = detector.result(held)[0];
            const std::uint32_t before = found.results;
            found.results              = m.results();
            ASSERT_EQ(found.results, detector.results_ready(held)) << at;
            ASSERT_TRUE(same_bits(m.read(entry.period), result.period)) << at;
            ASSERT_TRUE(same_bits(m.read(entry.aperiodicity), result.aperiodicity)) << at;
            if constexpr (Metered) {
                const auto& meter = catenae::stage<example::level_t>(chain);
                const float want =
                    example::level_t::dbfs(meter.result(Chain::template stage_state<example::level_t>(mem->state))[0]);
                ASSERT_TRUE(same_bits(m.read(level), want)) << at;
            }
            found.pitched += found.results != before && result.period > 0.0f ? 1u : 0u;
            found.period = result.period;
            found.out.insert(found.out.end(), via_c.begin(), via_c.end());
            at += frames;
            ++call;
        }
    }

    /// The entry and `chain` over what a chain without `sanitize`, or a detector of another highest
    /// pitch, would read otherwise: two sines whose periods, in frames of the detector's input, stand
    /// either side of its shortest lag, 5. The one of 4 is read as two of its periods, and by a
    /// search from a shorter lag as itself; the one of 5.2 is read as itself, and by a search from a
    /// longer lag as a multiple. Where `Struck`, a frame of each that is not a number stands a third
    /// of the way in, and what follows is read all the same.
    template <bool Metered, bool Struck, typename Chain>
    void runs_as_above_the_range(const char* name, const chain_entry& entry, read_float level, const Chain& chain,
                                 std::size_t factor) {
        struct sine {
            double period; ///< played
            double read;
        };
        for (const sine& played : {sine{4.0, 8.0}, sine{5.2, 5.2}}) {
            SCOPED_TRACE(played.period);
            std::vector<float> x(1800 * factor);
            for (std::size_t n = 0; n < x.size(); ++n) {
                const double turns = static_cast<double>(n) / (played.period * static_cast<double>(factor));
                x[n]               = static_cast<float>(0.25 * std::sin(k_two_pi * turns));
            }
            if constexpr (Struck) {
                x[x.size() / 3] = std::numeric_limits<float>::quiet_NaN();
            }
            heard found;
            ASSERT_NO_FATAL_FAILURE(runs_as<Metered>(name, entry, level, chain, x, found));
            EXPECT_NEAR(static_cast<double>(found.period), played.read, 0.01) << name;
        }
    }

    // Each factor's entry is the example's chain at that factor: what it writes, and after every
    // call what its detector and its meter hold, over a tone and then noise at 12 kHz times the
    // factor, so that the detector hears 12 kHz, and over a pitch above its range with a frame that
    // is not a number in it. The tone is read as 220 Hz and the noise has no pitch.
    //
    // @relation(CAT-CAPI-006, scope=function)
    TEST(capi, EachFactorsEntryIsTheExamplesChainAndReadsItsAnalyzers) {
        const auto each = [](const char* name, const chain_entry& entry, read_float level, const auto& chain,
                             std::size_t factor) {
            const double       rate = 12000.0 * static_cast<double>(factor);
            std::vector<float> x    = tone(rate, static_cast<std::size_t>(rate) / 4);
            const auto         hiss = noise(x.size() / 2, 5u);
            heard              sung;
            ASSERT_NO_FATAL_FAILURE(runs_as<true>(name, entry, level, chain, x, sung));
            EXPECT_GE(sung.results, 20u) << name;
            EXPECT_NEAR(rate / (static_cast<double>(factor) * static_cast<double>(sung.period)), 220.0, 0.1) << name;
            x.insert(x.end(), hiss.begin(), hiss.end());
            heard both;
            ASSERT_NO_FATAL_FAILURE(runs_as<true>(name, entry, level, chain, x, both));
            EXPECT_GT(both.results, sung.results) << name;
            EXPECT_EQ(both.period, 0.0f) << name << ": noise has no pitch";
            ASSERT_NO_FATAL_FAILURE((runs_as_above_the_range<true, true>(name, entry, level, chain, factor)));
        };
        each("pitch_by_2", CATINUUM_C_TEST_ENTRY(pitch_by_2), catinuum_c_pitch_by_2_level, example::pitch_by<2>, 2);
        each("pitch_by_3", CATINUUM_C_TEST_ENTRY(pitch_by_3), catinuum_c_pitch_by_3_level, example::pitch_by<3>, 3);
        each("pitch_by_4", CATINUUM_C_TEST_ENTRY(pitch_by_4), catinuum_c_pitch_by_4_level, example::pitch_by<4>, 4);
        each("pitch_by_8", CATINUUM_C_TEST_ENTRY(pitch_by_8), catinuum_c_pitch_by_8_level, example::pitch_by<8>, 8);
        each("pitch_by_16", CATINUUM_C_TEST_ENTRY(pitch_by_16), catinuum_c_pitch_by_16_level, example::pitch_by<16>,
             16);
    }

    // The two entries that leave a part of the chain by 4 out are that chain, written here again,
    // bit for bit. What each part is for is heard through them: a sample that is not a number takes
    // every later result of the chain without `sanitize` and none of the whole chain's, and the chain
    // without its low-pass writes the decimator's output, which is not the low-pass's. Each holds the
    // example's detector, by a pitch above its range and by noise, which has it search every lag, and
    // the chain without its low-pass still has its `sanitize`.
    //
    // @relation(CAT-CAPI-006, scope=function)
    TEST(capi, TheChainsWithoutAPartAreTheirChains) {
        const auto unsanitized = catenae::iir_down_by<float, 1, 4, catenae::economy>{}
                                 | catenae::butterworth<float, 1, 2>{example::low_pass_at_0_2}
                                 | catenae::tap{example::level_t{}} | catenae::tap{example::detector};
        const auto unfiltered = catenae::sanitize<float, 1>{} | catenae::iir_down_by<float, 1, 4, catenae::economy>{}
                                | catenae::tap{example::level_t{}} | catenae::tap{example::detector};
        std::vector<float> x = tone(48000.0, 24000);
        heard              whole;
        heard              open;
        heard              bright;
        ASSERT_NO_FATAL_FAILURE(runs_as<true>("pitch_by_4", CATINUUM_C_TEST_ENTRY(pitch_by_4),
                                              catinuum_c_pitch_by_4_level, example::pitch_by<4>, x, whole));
        ASSERT_NO_FATAL_FAILURE(runs_as<true>("pitch_unsanitized", CATINUUM_C_TEST_ENTRY(pitch_unsanitized),
                                              catinuum_c_pitch_unsanitized_level, unsanitized, x, open));
        ASSERT_NO_FATAL_FAILURE(runs_as<true>("pitch_unfiltered", CATINUUM_C_TEST_ENTRY(pitch_unfiltered),
                                              catinuum_c_pitch_unfiltered_level, unfiltered, x, bright));
        // Finite input: sanitize passes every sample, so the chain without it writes the same.
        EXPECT_EQ(open.out, whole.out);
        EXPECT_EQ(open.pitched, whole.pitched);
        EXPECT_NE(bright.out, whole.out);
        EXPECT_GT(bright.pitched, 0u);
        // One sample that is not a number, a tenth of a second in.
        x[4800] = std::numeric_limits<float>::quiet_NaN();
        heard mended;
        heard broken;
        ASSERT_NO_FATAL_FAILURE(runs_as<true>("pitch_by_4", CATINUUM_C_TEST_ENTRY(pitch_by_4),
                                              catinuum_c_pitch_by_4_level, example::pitch_by<4>, x, mended));
        ASSERT_NO_FATAL_FAILURE(runs_as<true>("pitch_unsanitized", CATINUUM_C_TEST_ENTRY(pitch_unsanitized),
                                              catinuum_c_pitch_unsanitized_level, unsanitized, x, broken));
        EXPECT_EQ(mended.results, broken.results);
        EXPECT_NEAR(48000.0 / (4.0 * static_cast<double>(mended.period)), 220.0, 0.1);
        EXPECT_EQ(broken.period, 0.0f) << "no pitch after the sample, to the end";
        EXPECT_LT(broken.pitched, mended.pitched);
        ASSERT_NO_FATAL_FAILURE(
            (runs_as_above_the_range<true, false>("pitch_unsanitized", CATINUUM_C_TEST_ENTRY(pitch_unsanitized),
                                                  catinuum_c_pitch_unsanitized_level, unsanitized, 4)));
        ASSERT_NO_FATAL_FAILURE(
            (runs_as_above_the_range<true, true>("pitch_unfiltered", CATINUUM_C_TEST_ENTRY(pitch_unfiltered),
                                                 catinuum_c_pitch_unfiltered_level, unfiltered, 4)));
        const std::vector<float> hiss = noise(12000, 5u);
        heard                    open_hiss;
        heard                    bright_hiss;
        ASSERT_NO_FATAL_FAILURE(runs_as<true>("pitch_unsanitized", CATINUUM_C_TEST_ENTRY(pitch_unsanitized),
                                              catinuum_c_pitch_unsanitized_level, unsanitized, hiss, open_hiss));
        ASSERT_NO_FATAL_FAILURE(runs_as<true>("pitch_unfiltered", CATINUUM_C_TEST_ENTRY(pitch_unfiltered),
                                              catinuum_c_pitch_unfiltered_level, unfiltered, hiss, bright_hiss));
    }

    /// A status as the C ABI gives a designer's.
    catenae_c_status as_said(catenae::status said) {
        return static_cast<catenae_c_status>(said);
    }

    // The detector alone, as it ships, is the example's in a tap: it passes its input, and after
    // every call reads what the example's detector holds, over a tone and then noise at its own rate,
    // and over a pitch above its range.
    //
    // @relation(CAT-CAPI-006, scope=function)
    TEST(capi, TheDetectorAloneIsTheExamples) {
        const auto         entry = CATINUUM_C_TEST_ENTRY(detector);
        const auto         chain = catenae::chain(catenae::tap{example::detector});
        std::vector<float> x     = tone(12000.0, 3000);
        const auto         hiss  = noise(1500, 5u);
        heard              sung;
        ASSERT_NO_FATAL_FAILURE(runs_as<false>("detector", entry, nullptr, chain, x, sung));
        EXPECT_EQ(sung.out, x) << "a tap passes its input";
        EXPECT_EQ(sung.results, 25u);
        EXPECT_NEAR(12000.0 / static_cast<double>(sung.period), 220.0, 0.1);
        x.insert(x.end(), hiss.begin(), hiss.end());
        heard both;
        ASSERT_NO_FATAL_FAILURE(runs_as<false>("detector", entry, nullptr, chain, x, both));
        EXPECT_EQ(both.period, 0.0f) << "noise has no pitch";
        ASSERT_NO_FATAL_FAILURE((runs_as_above_the_range<false, true>("detector", entry, nullptr, chain, 1)));
    }

    // The detector alone: as it ships its lags are the example's; made from a spec's numbers it is the
    // detector the designer makes of that spec, bit for bit, and its lags are that design's; numbers
    // the designer refuses are the designer's status, and change nothing.
    //
    // @relation(CAT-CAPI-006, CAT-CAPI-007, scope=function)
    TEST(capi, TheDetectorMadeFromNumbersIsTheDesigners) {
        using spec_t       = catinuum::yin_spec<float>;
        const auto   entry = CATINUUM_C_TEST_ENTRY(detector);
        entry_memory m(entry);
        ASSERT_EQ(m.copy(), CATENAE_C_OK);
        const auto lags = [&m]() {
            std::array<std::uint32_t, 2> found{};
            EXPECT_EQ(catinuum_c_detector_lags(m.configuration.get(), m.l.configuration_size, m.state.get(),
                                               m.l.state_size, found.data(), found.size()),
                      CATENAE_C_OK);
            return found;
        };
        const auto make = [&m](const spec_t& spec, std::size_t size) {
            return catinuum_c_detector_make(m.configuration.get(), size, static_cast<double>(spec.lowest),
                                            static_cast<double>(spec.highest), static_cast<double>(spec.threshold));
        };
        ASSERT_EQ(m.init(), CATENAE_C_OK);
        EXPECT_EQ(lags(), (std::array<std::uint32_t, 2>{example::detector.design().shortest(),
                                                        example::detector.design().longest()}));

        // What the designer refuses, each as it says, and the configuration as it was.
        std::vector<unsigned char> before(m.l.configuration_size);
        std::memcpy(before.data(), m.configuration.get(), before.size());
        const float nan = std::numeric_limits<float>::quiet_NaN();
        for (const spec_t& refused :
             {spec_t{}.with_threshold(1.5f), spec_t{}.with_lowest(nan), spec_t{}.with_lowest(0.2f).with_highest(0.1f),
              spec_t{}.with_lowest(1.0f / 400.0f), spec_t{}.with_highest(0.75f)}) {
            const auto said = example::detector_t::from_spec(refused);
            ASSERT_FALSE(said.has_value());
            EXPECT_EQ(make(refused, m.l.configuration_size), as_said(said.error()));
        }
        EXPECT_EQ(make(spec_t{}.with_threshold(1.5f), m.l.configuration_size), CATENAE_C_INVALID_ARGUMENT);
        EXPECT_EQ(make(spec_t{}.with_lowest(1.0f / 400.0f), m.l.configuration_size), CATENAE_C_OUT_OF_RANGE);
        // A number past float's largest, either way, is refused, as the designer refuses an infinity.
        EXPECT_EQ(catinuum_c_detector_make(m.configuration.get(), m.l.configuration_size, 0.0, 1e300, 0.1),
                  CATENAE_C_OUT_OF_RANGE);
        EXPECT_EQ(catinuum_c_detector_make(m.configuration.get(), m.l.configuration_size, 0.0, 0.0, 1e300),
                  CATENAE_C_INVALID_ARGUMENT);
        EXPECT_EQ(catinuum_c_detector_make(m.configuration.get(), m.l.configuration_size, -1e300, 0.0, 0.1),
                  CATENAE_C_INVALID_ARGUMENT);
        EXPECT_EQ(std::memcmp(before.data(), m.configuration.get(), before.size()), 0);
        // A pitch nearer 0 than float reaches is one not given, as a 0 is: the type's own bound.
        EXPECT_EQ(catinuum_c_detector_make(m.configuration.get(), m.l.configuration_size, 1e-46, 0.175, 0.1),
                  CATENAE_C_OK);
        EXPECT_EQ(lags(), (std::array<std::uint32_t, 2>{5u, 300u}));
        EXPECT_EQ(catinuum_c_detector_make(m.configuration.get(), m.l.configuration_size, 0.0, 1e-46, 0.1),
                  CATENAE_C_OK);
        EXPECT_EQ(lags(), (std::array<std::uint32_t, 2>{2u, 300u}));

        // 48 to 1500 Hz at 12 kHz, at a threshold of 0.15.
        const spec_t spec = spec_t{}
                                .with_lowest(catenae::cycles_per_sample(48.0f, 12000.0f))
                                .with_highest(catenae::cycles_per_sample(1500.0f, 12000.0f))
                                .with_threshold(0.15f);
        const auto made = example::detector_t::from_spec(spec);
        ASSERT_TRUE(made.has_value());
        EXPECT_EQ(make(spec, m.l.configuration_size - 1), CATENAE_C_WRONG_SIZE);
        ASSERT_EQ(make(spec, m.l.configuration_size), CATENAE_C_OK);
        EXPECT_NE(std::memcmp(before.data(), m.configuration.get(), before.size()), 0);
        EXPECT_EQ(lags(), (std::array<std::uint32_t, 2>{8u, 250u}));
        EXPECT_EQ(lags(), (std::array<std::uint32_t, 2>{made->design().shortest(), made->design().longest()}));

        // The made detector and the shipped one, each against its chain. A tone of 2 kHz, a period
        // of 6 frames, is under the made design's shortest lag and inside the shipped one's range;
        // then a tone of 200 Hz in noise, whose dip is under the made threshold and over the shipped
        // one, so the threshold the numbers gave is heard.
        std::vector<float> x(12000);
        const auto         hiss = noise(x.size(), 11u);
        for (std::size_t n = 0; n < x.size() / 2; ++n) {
            x[n] = static_cast<float>(0.25 * std::sin(k_two_pi * static_cast<double>(n) / 6.0));
        }
        for (std::size_t n = x.size() / 2; n < x.size(); ++n) {
            x[n] = static_cast<float>(0.25 * std::sin(k_two_pi * static_cast<double>(n) / 60.0)) + 0.23f * hiss[n];
        }
        const auto restored = [&m]() { return m.copy(); };
        heard      narrowed;
        float      multiple = 0.0f; // the made detector's period at the end of the tone of 2 kHz
        {
            SCOPED_TRACE("made");
            // runs_as copies the shipped configuration into storage of its own, so the made one is
            // run here: the entry's storage as it stands, against the designer's chain.
            const flushing_as_built flushing;
            ASSERT_EQ(m.init(), CATENAE_C_OK);
            const auto chain = catenae::chain(catenae::tap{*made});
            using chain_t    = decltype(chain);
            auto mem         = std::make_unique<catenae::memory_of<chain_t>>();
            chain.reset(mem->state);
            const auto&        held = chain_t::stage_state<example::detector_t>(mem->state);
            std::vector<float> via_c;
            for (std::size_t at = 0; at < x.size(); at += 100) {
                ASSERT_NO_FATAL_FAILURE(m.process(x.data() + at, 100, via_c));
                std::array<float, 100> direct{};
                ASSERT_EQ(chain.process(*mem, catenae::span<const float>(x.data() + at, 100), direct), 100u);
                ASSERT_EQ(std::memcmp(via_c.data(), direct.data(), sizeof direct), 0) << at;
                ASSERT_EQ(std::memcmp(direct.data(), x.data() + at, sizeof direct), 0) << "a tap passes its input";
                const auto& result = chain.stage<0>().result(held)[0];
                ASSERT_EQ(m.results(), chain.stage<0>().results_ready(held)) << at;
                ASSERT_TRUE(same_bits(m.read(entry.period), result.period)) << at;
                ASSERT_TRUE(same_bits(m.read(entry.aperiodicity), result.aperiodicity)) << at;
                narrowed.period = result.period;
                multiple        = at < x.size() / 2 ? result.period : multiple;
                narrowed.pitched += result.period > 0.0f && result.aperiodicity > 0.1f && at >= x.size() / 2 ? 1u : 0u;
            }
            EXPECT_EQ(m.results(), 100u);
            EXPECT_GT(narrowed.pitched, 0u) << "no result with a dip between the two thresholds";
            EXPECT_NEAR(static_cast<double>(narrowed.period), 60.0, 3.0);
        }
        ASSERT_EQ(restored(), CATENAE_C_OK);
        heard shipped;
        ASSERT_NO_FATAL_FAILURE(
            runs_as<false>("detector", entry, nullptr, catenae::chain(catenae::tap{example::detector}), x, shipped));
        EXPECT_EQ(shipped.period, 0.0f) << "the noise is over the shipped threshold";
        EXPECT_GT(multiple, 7.0f) << "a multiple of the period, the made design's range holding no 6";
    }

    // Storage that is not the entry's is a status and never the handler: a configuration's exact
    // size, a state's at least, each aligned and neither null.
    //
    // @relation(CAT-CAPI-005, scope=function)
    TEST(capi, StorageThatIsNotTheEntrysIsAStatus) {
        entry_memory m(CATINUUM_C_TEST_ENTRY(pitch_by_3));
        const auto&  l = m.l;
        EXPECT_EQ(catinuum_c_pitch_by_3_configuration_copy(m.configuration.get(), l.configuration_size - 1),
                  CATENAE_C_WRONG_SIZE);
        storage roomy(l.configuration_size + 64, l.configuration_align);
        ASSERT_EQ(catinuum_c_pitch_by_3_configuration_copy(roomy.get(), l.configuration_size + 64), CATENAE_C_OK);
        EXPECT_EQ(catinuum_c_pitch_by_3_init(roomy.get(), l.configuration_size + 64, m.state.get(), l.state_size),
                  CATENAE_C_WRONG_SIZE);
        EXPECT_EQ(catinuum_c_pitch_by_3_configuration_copy(nullptr, l.configuration_size), CATENAE_C_NULL);
        storage odd(l.configuration_size, l.configuration_align, true);
        if (l.configuration_align > 1) {
            EXPECT_EQ(catinuum_c_pitch_by_3_configuration_copy(odd.get(), l.configuration_size), CATENAE_C_MISALIGNED);
        }
        ASSERT_EQ(m.copy(), CATENAE_C_OK);
        EXPECT_EQ(
            catinuum_c_pitch_by_3_init(m.configuration.get(), l.configuration_size, m.state.get(), l.state_size - 1),
            CATENAE_C_WRONG_SIZE);
        EXPECT_EQ(catinuum_c_pitch_by_3_init(m.configuration.get(), l.configuration_size, nullptr, l.state_size),
                  CATENAE_C_NULL);
        storage larger(l.state_size + 64, l.state_align);
        EXPECT_EQ(
            catinuum_c_pitch_by_3_init(m.configuration.get(), l.configuration_size, larger.get(), l.state_size + 64),
            CATENAE_C_OK);
        storage odd_state(l.state_size, l.state_align, true);
        EXPECT_EQ(
            catinuum_c_pitch_by_3_init(m.configuration.get(), l.configuration_size, odd_state.get(), l.state_size),
            CATENAE_C_MISALIGNED);
        EXPECT_EQ(m.init(), CATENAE_C_OK);
    }

    // A caller's buffers that cannot be run are a status: an output one frame short of what the call
    // writes, by 3 a count that depends on where the chain stands, a null buffer, and a reader given
    // another count than its row's. The section's ports are one value a frame, so no count of values
    // is a part of a frame.
    //
    // @relation(CAT-CAPI-001, CAT-CAPI-005, scope=function)
    TEST(capi, ACallersBuffersThatCannotBeRunAreAStatus) {
        EXPECT_EQ(CATENAE_C_OK, 0);
        EXPECT_EQ(CATENAE_C_WRONG_SIZE, 4);
        EXPECT_EQ(CATENAE_C_OUTPUT_TOO_SMALL, 7);
        EXPECT_EQ(CATENAE_C_NULL, 8);
        const flushing_as_built flushing;
        entry_memory            m(CATINUUM_C_TEST_ENTRY(pitch_by_3));
        const auto&             l = m.l;
        ASSERT_EQ(m.copy(), CATENAE_C_OK);
        ASSERT_EQ(m.init(), CATENAE_C_OK);
        std::array<float, 64> in{};
        std::array<float, 64> out{};
        std::size_t           written = 99;
        const auto            run     = [&](const float* x, std::size_t nx, float* y, std::size_t ny, std::size_t* w) {
            return catinuum_c_pitch_by_3_process(m.configuration.get(), l.configuration_size, m.state.get(),
                                                                l.state_size, m.workspace.get(), l.workspace_size, x, nx, y, ny, w);
        };
        const auto promised = [&](std::size_t frames) {
            std::size_t n = 0;
            EXPECT_EQ(catinuum_c_pitch_by_3_outputs_for(m.configuration.get(), l.configuration_size, m.state.get(),
                                                        l.state_size, frames, &n),
                      CATENAE_C_OK);
            return n;
        };
        // Six calls of 64 frames are 128 of the detector's: 21 or 22 a call, as the chain stands.
        std::size_t total = 0;
        for (int call = 0; call < 6; ++call) {
            const std::size_t frames = promised(in.size());
            EXPECT_TRUE(frames == 21 || frames == 22) << frames;
            EXPECT_EQ(run(in.data(), in.size(), out.data(), frames - 1, &written), CATENAE_C_OUTPUT_TOO_SMALL);
            EXPECT_EQ(written, 99u) << "a refused call writes nothing";
            EXPECT_EQ(run(nullptr, in.size(), out.data(), out.size(), &written), CATENAE_C_NULL);
            EXPECT_EQ(run(in.data(), in.size(), nullptr, out.size(), &written), CATENAE_C_NULL);
            EXPECT_EQ(run(in.data(), in.size(), out.data(), out.size(), nullptr), CATENAE_C_NULL);
            EXPECT_EQ(promised(in.size()), frames) << "a refused call moves nothing";
            ASSERT_EQ(run(in.data(), in.size(), out.data(), frames, &written), CATENAE_C_OK);
            EXPECT_EQ(written, frames);
            total += written;
            written = 99;
        }
        EXPECT_EQ(total, 128u);
        EXPECT_EQ(catinuum_c_pitch_by_3_outputs_for(m.configuration.get(), l.configuration_size, m.state.get(),
                                                    l.state_size, 64, nullptr),
                  CATENAE_C_NULL);

        // A reader writes its row's count of values, and is told that count.
        float value = 7.0f;
        EXPECT_EQ(catinuum_c_pitch_by_3_period(m.configuration.get(), l.configuration_size, m.state.get(), l.state_size,
                                               &value, 2),
                  CATENAE_C_WRONG_SIZE);
        EXPECT_EQ(catinuum_c_pitch_by_3_period(m.configuration.get(), l.configuration_size, m.state.get(), l.state_size,
                                               nullptr, 1),
                  CATENAE_C_NULL);
        EXPECT_EQ(catinuum_c_pitch_by_3_period(m.configuration.get(), l.configuration_size - 1, m.state.get(),
                                               l.state_size, &value, 1),
                  CATENAE_C_WRONG_SIZE);
        EXPECT_EQ(value, 7.0f);
        EXPECT_EQ(catinuum_c_pitch_by_3_period(m.configuration.get(), l.configuration_size, m.state.get(), l.state_size,
                                               &value, 1),
                  CATENAE_C_OK);
        EXPECT_EQ(value, 0.0f) << "silence has no pitch";
        entry_memory                 alone(CATINUUM_C_TEST_ENTRY(detector));
        std::array<std::uint32_t, 2> lags{};
        ASSERT_EQ(alone.copy(), CATENAE_C_OK);
        ASSERT_EQ(alone.init(), CATENAE_C_OK);
        EXPECT_EQ(catinuum_c_detector_lags(alone.configuration.get(), alone.l.configuration_size, alone.state.get(),
                                           alone.l.state_size, lags.data(), 1),
                  CATENAE_C_WRONG_SIZE);
    }

    template <typename T>
    void fill(std::vector<T>& values, std::uint32_t& seed) {
        for (T& v : values) {
            seed = seed * 1664525u + 1013904223u;
            v    = static_cast<T>(static_cast<double>(seed >> 8) / 33554432.0 - 0.25);
        }
    }

    template <typename T>
    bool all_finite(const T* values, std::size_t count) {
        return std::all_of(values, values + count, [](T v) { return std::isfinite(static_cast<double>(v)); });
    }

    template <typename T>
    bool none_nan(const T* values, std::size_t count) {
        return std::none_of(values, values + count, [](T v) { return std::isnan(static_cast<double>(v)); });
    }

    /// An entry's configuration and state, kept for its readers.
    struct held_entry {
        catenae_c_layout         l{};
        std::unique_ptr<storage> configuration;
        std::unique_ptr<storage> state;
    };

    template <typename In, typename Out>
    struct run_entry {
        void (*layout)(catenae_c_layout*);
        catenae_c_status (*copy)(void*, std::size_t);
        catenae_c_status (*init)(const void*, std::size_t, void*, std::size_t);
        catenae_c_status (*outputs_for)(const void*, std::size_t, const void*, std::size_t, std::size_t, std::size_t*);
        catenae_c_status (*process)(const void*, std::size_t, void*, std::size_t, void*, std::size_t, const In*,
                                    std::size_t, Out*, std::size_t, std::size_t*);
    };

    /// A chain entry from the configuration it ships, in sixteen calls of 64 frames.
    template <typename In, std::size_t InValues, typename Out, std::size_t OutValues>
    void run_chain(const char* name, const run_entry<In, Out>& e, held_entry& held) {
        SCOPED_TRACE(name);
        e.layout(&held.l);
        const catenae_c_layout& l = held.l;
        held.configuration        = std::make_unique<storage>(l.configuration_size, l.configuration_align);
        held.state                = std::make_unique<storage>(l.state_size, l.state_align);
        storage workspace(l.workspace_size, l.workspace_align);
        void*   c = held.configuration->get();
        void*   s = held.state->get();
        ASSERT_EQ(e.copy(c, l.configuration_size), CATENAE_C_OK);
        ASSERT_EQ(e.init(c, l.configuration_size, s, l.state_size), CATENAE_C_OK);
        std::uint32_t   seed = 3;
        std::vector<In> in(64 * InValues);
        for (int call = 0; call < 16; ++call) {
            fill(in, seed);
            std::size_t frames = 0;
            ASSERT_EQ(e.outputs_for(c, l.configuration_size, s, l.state_size, 64, &frames), CATENAE_C_OK) << call;
            std::vector<Out> out(frames * OutValues);
            std::size_t      written = 0;
            ASSERT_EQ(e.process(c, l.configuration_size, s, l.state_size, workspace.get(), l.workspace_size, in.data(),
                                in.size(), out.data(), out.size(), &written),
                      CATENAE_C_OK)
                << call;
            ASSERT_EQ(written, out.size()) << call;
            ASSERT_TRUE(all_finite(out.data(), out.size())) << call;
        }
    }

    // @relation(CAT-CAPI-006, scope=function)
    TEST(capi, EveryEntryRunsFromTheConfigurationItShips) {
        // Every row of the manifest: each chain in sixteen calls of 64 frames, each writing exactly
        // the values its outputs_for promised, its output finite; then each reader, none of its
        // values NaN. The notebook runs every entry too, on one host; this runs them wherever the
        // battery runs, the thread flushing subnormals as the build states.
        const flushing_as_built           flushing;
        std::map<std::string, held_entry> held;
#define CATINUUM_C_TEST_RUN_CHAIN(name, in_type, in_vpf, out_type, out_vpf, ccap, calign, scap, salign, wcap, walign,  \
                                  share)                                                                               \
    run_chain<in_type, in_vpf, out_type, out_vpf>(                                                                     \
        #name,                                                                                                         \
        run_entry<in_type, out_type>{catinuum_c_##name##_layout, catinuum_c_##name##_configuration_copy,               \
                                     catinuum_c_##name##_init, catinuum_c_##name##_outputs_for,                        \
                                     catinuum_c_##name##_process},                                                     \
        held[#name]);
#define CATINUUM_C_TEST_COUNT(...) ++rows;
#define CATINUUM_C_TEST_READ(name, reader, value_type, count)                                                          \
    {                                                                                                                  \
        const auto                    found = held.find(#name);                                                        \
        std::array<value_type, count> values{};                                                                        \
        if (found == held.end() || !found->second.configuration || !found->second.state) {                             \
            ADD_FAILURE() << #name "_" #reader " reads an entry that did not run";                                     \
        }                                                                                                              \
        else {                                                                                                         \
            const held_entry& e = found->second;                                                                       \
            EXPECT_EQ(catinuum_c_##name##_##reader(e.configuration->get(), e.l.configuration_size, e.state->get(),     \
                                                   e.l.state_size, values.data(), count),                              \
                      CATENAE_C_OK)                                                                                    \
                << #name "_" #reader;                                                                                  \
            EXPECT_TRUE(none_nan(values.data(), values.size())) << #name "_" #reader;                                  \
        }                                                                                                              \
    }
        CATINUUM_C_MANIFEST(CATINUUM_C_TEST_RUN_CHAIN, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                            CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                            CATENAE_C_SKIP, CATENAE_C_SKIP)
        std::size_t rows = 0;
        CATINUUM_C_MANIFEST(CATINUUM_C_TEST_COUNT, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                            CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                            CATENAE_C_SKIP, CATENAE_C_SKIP)
        EXPECT_EQ(held.size(), rows); // each entry's name its own
        CATINUUM_C_MANIFEST(CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                            CATINUUM_C_TEST_READ, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP, CATENAE_C_SKIP,
                            CATENAE_C_SKIP, CATENAE_C_SKIP)
#undef CATINUUM_C_TEST_RUN_CHAIN
#undef CATINUUM_C_TEST_COUNT
#undef CATINUUM_C_TEST_READ
    }

} // namespace
