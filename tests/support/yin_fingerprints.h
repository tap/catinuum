/// @file yin_fingerprints.h
/// @brief The pitch detector's pins: the fingerprints of its rows and of its results over the
/// battery's signals, in float and in double.
//
// Copyright 2026 Timothy Place
//
// Each is the FNV-1a-64 of the values' bits, a value a step. The battery prints each as a
// "[ pin yin ]" line in this form, and a pin moves only in a change that means to move the numbers,
// its new value copied from the battery's own output. They were recorded under GCC 13 on x86-64
// with contraction off, and are the same on every leg.

#ifndef CATINUUM_TESTS_SUPPORT_YIN_FINGERPRINTS_H
#define CATINUUM_TESTS_SUPPORT_YIN_FINGERPRINTS_H

#include <cstdint>

namespace yin_fingerprints {

    /// A pin: what was run, and its fingerprint in each format.
    struct row {
        const char*   name;
        std::uint64_t f32;
        std::uint64_t f64;
    };

    inline constexpr row rows[] = {
        {"rows", 0x37ff7eca03f0b149ull, 0xc04cdde1fa8e51a3ull},
        {"usual: a saw of 77.3 frames", 0x56a384076903728full, 0xa9f5e4020b9fe8d1ull},
        {"usual: a tone of 41.3 frames, last bits", 0x61103b1bf2ae68ddull, 0x43b33a8b42637e71ull},
        {"small: two notes and silence", 0x71d51130a5155619ull, 0x82d45b0ee2c42132ull},
        {"small: a tone under noise", 0x957485b35f108617ull, 0x99f90df32d43aa78ull},
        {"small: a tone under noise, last bits", 0x1fc111a9d0d19afcull, 0x91b25d9e956a1374ull},
        {"small: noise", 0xed196b61a80fb659ull, 0x35fdb0970e15a1f5ull},
        {"small: a tone of 5.3 frames", 0xd79ccaed413b9e88ull, 0x4074828ab6afc32eull},
        {"small: two channels", 0x0a92588798cce700ull, 0x9710d88917e1cb9aull},
        {"small: two channels, last bits", 0xbbc67b83acb146e9ull, 0x018a8729fbbc460aull},
        {"a longest period of 7 frames", 0x48c0aed851711bb5ull, 0x1cab83a31efd83f5ull},
        {"a longest period of 7 frames, last bits", 0x48c0aed851711bb5ull, 0x449b1fc8ac6afa66ull},
        {"usual: a saw of 201.7 frames under noise", 0xd38e3cacf9e9dceeull, 0x3202ca90b6646bcaull},
        {"usual: a saw of 201.7 frames under noise, last bits", 0x4770f2274cdbc318ull, 0xe8dc2cc3998d79ffull},
        {"usual: three notes and silence", 0x7e4ea85d818ac6dbull, 0x8cf8a60d1e20499eull},
        {"usual: noise", 0xf3b928d3a0d8283eull, 0x7a44f7576d2b6f79ull},
        {"usual: two channels", 0x551a20609092ec88ull, 0xe0dfa77f4f0264f1ull},
        {"usual: two channels, last bits", 0x1b62b9a543b0b8c8ull, 0x9e763664d646e755ull},
    };

} // namespace yin_fingerprints

#endif // CATINUUM_TESTS_SUPPORT_YIN_FINGERPRINTS_H
