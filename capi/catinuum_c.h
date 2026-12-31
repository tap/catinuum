/* @file catinuum_c.h
 * @brief catinuum's C ABI: its manifest's entries as C functions under the prefix catinuum_c_, by
 * catenae's machinery (catenae's capi/catenae_c_entries.h), for its notebooks and any C caller.
 *
 * Copyright 2026 Timothy Place
 *
 * Its statuses and layouts are catenae's (catenae_c_abi.h), and so is what each kind of row
 * exports (catenae's capi/catenae_c.h); a caller sizes an entry's storage with
 * CATENAE_C_STORAGE(catinuum_c_, name, part, var).
 */
#ifndef CATINUUM_CAPI_CATINUUM_C_H
#define CATINUUM_CAPI_CATINUUM_C_H

#include "catenae_c_abi.h"
#include "catinuum_manifest.h"

#define CATENAE_C_PREFIX catinuum_c_
#define CATENAE_C_THIS_MANIFEST CATINUUM_C_MANIFEST
#include "catenae_c_entries.h"
#undef CATENAE_C_THIS_MANIFEST
#undef CATENAE_C_PREFIX

#endif // CATINUUM_CAPI_CATINUUM_C_H
