/* Copyright 2026 Timothy Place
 *
 * A C11 consumer of catinuum's C ABI: the header compiles as C, catenae's storage macro sizes static
 * storage under catinuum's prefix, the chain by 4 runs over a tone and its period is read, and the
 * detector alone is made from numbers. capi.AC11ConsumerRunsAnEntry passes when it prints its line. */
#include <stdio.h>
#include <string.h>

#include "catinuum_c.h"

static CATENAE_C_STORAGE(catinuum_c_, pitch_by_4, configuration, s_configuration);
static CATENAE_C_STORAGE(catinuum_c_, pitch_by_4, state, s_state);
static CATENAE_C_STORAGE(catinuum_c_, pitch_by_4, workspace, s_workspace);

static CATENAE_C_STORAGE(catinuum_c_, detector, configuration, s_detector);
static CATENAE_C_STORAGE(catinuum_c_, detector, state, s_detector_state);

/* The detector alone, made from a spec's numbers: a lowest pitch its type does not reach is the
 * designer's refusal, and a range of 1/250 to 1/8 of a cycle per sample searches lags 8 to 250. */
static int makes_a_detector(void) {
    catenae_c_layout layout;
    uint32_t         lags[2] = {0, 0};
    int              ok      = 1;

    catinuum_c_detector_layout(&layout);
    ok = ok && layout.configuration_size <= sizeof s_detector && layout.state_size <= sizeof s_detector_state;
    ok = ok && catinuum_c_detector_configuration_copy(s_detector, layout.configuration_size) == CATENAE_C_OK;
    ok = ok
         && catinuum_c_detector_make(s_detector, layout.configuration_size, 0.0025, 0.125, 0.1)
                == CATENAE_C_OUT_OF_RANGE;
    ok = ok && catinuum_c_detector_make(s_detector, layout.configuration_size, 0.004, 0.125, 0.1) == CATENAE_C_OK;
    ok = ok
         && catinuum_c_detector_init(s_detector, layout.configuration_size, s_detector_state, layout.state_size)
                == CATENAE_C_OK;
    ok =
        ok
        && catinuum_c_detector_lags(s_detector, layout.configuration_size, s_detector_state, layout.state_size, lags, 2)
               == CATENAE_C_OK;
    printf("a detector made from numbers searches lags %u to %u\n", (unsigned)lags[0], (unsigned)lags[1]);
    return ok && lags[0] == 8 && lags[1] == 250;
}

int main(void) {
    catenae_c_layout layout;
    float            in[48];
    float            out[12];
    float            period  = 0.0f;
    float            depth   = 1.0f;
    uint32_t         results = 0;
    size_t           written = 0;
    size_t           frame   = 0;
    int              ok      = 1;
    int              call    = 0;
    int              i       = 0;

    /* The chain's filters are recursive: they run on a thread that flushes subnormals or does not, as
     * the build says it does, and the audit level checks it. */
    (void)catinuum_c_set_flush_to_zero(strstr(catinuum_c_build(), "ftz=1") != NULL ? 1 : 0);
    catinuum_c_pitch_by_4_layout(&layout);
    ok = ok && layout.configuration_size <= sizeof s_configuration && layout.state_size <= sizeof s_state
         && layout.workspace_size <= sizeof s_workspace;
    ok = ok && catinuum_c_pitch_by_4_configuration_copy(s_configuration, layout.configuration_size) == CATENAE_C_OK;
    ok = ok
         && catinuum_c_pitch_by_4_init(s_configuration, layout.configuration_size, s_state, layout.state_size)
                == CATENAE_C_OK;
    /* A triangle wave of 200 frames a period, 240 Hz at 48 kHz, in callbacks of 48 frames for a fifth
     * of a second: 50 frames of the detector's input a period. */
    for (call = 0; call < 200; ++call) {
        for (i = 0; i < 48; ++i, ++frame) {
            const int at = (int)(frame % 200);
            in[i]        = 0.005f * (float)(at < 100 ? at - 50 : 150 - at);
        }
        ok = ok
             && catinuum_c_pitch_by_4_process(s_configuration, layout.configuration_size, s_state, layout.state_size,
                                              s_workspace, layout.workspace_size, in, 48, out, 12, &written)
                    == CATENAE_C_OK;
        ok = ok && written == 12;
    }
    ok = ok
         && catinuum_c_pitch_by_4_period(s_configuration, layout.configuration_size, s_state, layout.state_size,
                                         &period, 1)
                == CATENAE_C_OK;
    ok = ok
         && catinuum_c_pitch_by_4_aperiodicity(s_configuration, layout.configuration_size, s_state, layout.state_size,
                                               &depth, 1)
                == CATENAE_C_OK;
    ok = ok
         && catinuum_c_pitch_by_4_results(s_configuration, layout.configuration_size, s_state, layout.state_size,
                                          &results, 1)
                == CATENAE_C_OK;
    printf("after %u results the period is %.3f frames of the detector's input, %.2f Hz at 48 kHz, aperiodicity %.4f\n",
           (unsigned)results, (double)period, period > 0.0f ? 48000.0 / (4.0 * (double)period) : 0.0, (double)depth);
    ok = ok && results == 20 && period > 49.95f && period < 50.05f && depth < 0.1f;
    ok = ok && makes_a_detector();
    ok = ok && catinuum_c_functions() > catinuum_c_entries();
    printf("%s, %u entries, %u functions\n", catinuum_c_build(), (unsigned)catinuum_c_entries(),
           (unsigned)catinuum_c_functions());
    printf("CATINUUM_C_CONSUMER ok=%d\n", ok);
    return ok ? 0 : 1;
}
