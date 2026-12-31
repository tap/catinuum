/* @file catinuum_manifest.h
 * @brief catinuum's C ABI manifest: the sections of rows its notebooks run, each a notebook's,
 * CATINUUM_C_<NOTEBOOK>(X, J, M, D, P, R, K, Y, B, BK, Q, E). catenae's capi/catenae_manifest.h says
 * what each kind of row and each column is.
 *
 * Copyright 2026 Timothy Place
 */
#ifndef CATINUUM_CAPI_CATINUUM_MANIFEST_H
#define CATINUUM_CAPI_CATINUUM_MANIFEST_H

/* clang-format off */

/* notebooks/pitch.ipynb: the chain of examples/pitch.h at each of its five factors, a host's rate in
   and the detector's out, with what its two analyzers hold: the detector's period, in frames of its own
   input, and its aperiodicity, its count of results since the reset, and the level beside it in dBFS. The
   chain by 4 without sanitize and the chain by 4 without its low-pass, read the same way. And the detector
   alone, at its own rate, made from a spec's numbers: the lags it then searches, the shortest and the
   longest, and the difference function its latest result was read from, at lags 0 to 309. */
#define CATINUUM_C_PITCH(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    X(pitch_by_2, float, 1, float, 1, 128, 16, 8832, 16, 576, 16, pitch_by_2) \
    X(pitch_by_3, float, 1, float, 1, 128, 16, 8896, 16, 576, 16, pitch_by_3) \
    X(pitch_by_4, float, 1, float, 1, 128, 16, 8896, 16, 704, 16, pitch_by_4) \
    X(pitch_by_8, float, 1, float, 1, 128, 16, 8896, 16, 768, 16, pitch_by_8) \
    X(pitch_by_16, float, 1, float, 1, 128, 16, 8960, 16, 768, 16, pitch_by_16) \
    X(pitch_unsanitized, float, 1, float, 1, 128, 16, 8896, 16, 448, 16, pitch_unsanitized) \
    X(pitch_unfiltered, float, 1, float, 1, 64, 16, 8896, 16, 704, 16, pitch_unfiltered) \
    X(detector, float, 1, float, 1, 64, 16, 8768, 16, 320, 16, detector) \
    M(detector, make, (double lowest, double highest, double threshold), (lowest, highest, threshold)) \
    R(pitch_by_2, period, float, 1) \
    R(pitch_by_2, aperiodicity, float, 1) \
    R(pitch_by_2, results, uint32_t, 1) \
    R(pitch_by_2, level, float, 1) \
    R(pitch_by_3, period, float, 1) \
    R(pitch_by_3, aperiodicity, float, 1) \
    R(pitch_by_3, results, uint32_t, 1) \
    R(pitch_by_3, level, float, 1) \
    R(pitch_by_4, period, float, 1) \
    R(pitch_by_4, aperiodicity, float, 1) \
    R(pitch_by_4, results, uint32_t, 1) \
    R(pitch_by_4, level, float, 1) \
    R(pitch_by_8, period, float, 1) \
    R(pitch_by_8, aperiodicity, float, 1) \
    R(pitch_by_8, results, uint32_t, 1) \
    R(pitch_by_8, level, float, 1) \
    R(pitch_by_16, period, float, 1) \
    R(pitch_by_16, aperiodicity, float, 1) \
    R(pitch_by_16, results, uint32_t, 1) \
    R(pitch_by_16, level, float, 1) \
    R(pitch_unsanitized, period, float, 1) \
    R(pitch_unsanitized, aperiodicity, float, 1) \
    R(pitch_unsanitized, results, uint32_t, 1) \
    R(pitch_unsanitized, level, float, 1) \
    R(pitch_unfiltered, period, float, 1) \
    R(pitch_unfiltered, aperiodicity, float, 1) \
    R(pitch_unfiltered, results, uint32_t, 1) \
    R(pitch_unfiltered, level, float, 1) \
    R(detector, period, float, 1) \
    R(detector, aperiodicity, float, 1) \
    R(detector, results, uint32_t, 1) \
    R(detector, lags, uint32_t, 2) \
    R(detector, difference, float, 310)

/* Every section. */
#define CATINUUM_C_MANIFEST(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    CATINUUM_C_PITCH(X, J, M, D, P, R, K, Y, B, BK, Q, E)

/* clang-format on */

#endif // CATINUUM_CAPI_CATINUUM_MANIFEST_H
