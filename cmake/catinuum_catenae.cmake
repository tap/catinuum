# Copyright 2026 Timothy Place
#
# catenae, which catinuum is written on, from a checkout at the commit catenae.pin names, as catedyn
# takes it (its cmake/catedyn_catenae.cmake, by catenae's docs/design/breakout.md, E26), which is the
# maintainer's choice for catinuum too (PLAN.md, P6). No submodule and no FetchContent:
#
#   - a project that includes catinuum and already has catenae's target keeps its own, and nothing
#     else is looked for;
#   - otherwise the checkout is CATINUUM_CATENAE_ROOT, by default ../catenae beside this tree
#     (scripts/fetch_catenae.sh puts one there at the pin), added as a subdirectory with its test
#     support where catinuum builds its battery;
#   - configure stops when the checkout is not at the pin, unless CATINUUM_CHECK_PIN is off (for
#     work on both trees at once, and the nightly against catenae's main).
#
# catenae's own options pass through as they are: CATENAE_CHECKS, CATENAE_FLUSH_TO_ZERO, the FFT
# back ends and the cross toolchains (cmake/ and platform/ of the checkout).

file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../catenae.pin" _catinuum_pin LIMIT_COUNT 1)
set(CATINUUM_CATENAE_PIN "${_catinuum_pin}" CACHE INTERNAL "the commit of catenae catinuum is built on")

if(TARGET catenae::catenae)
    message(STATUS "catinuum: catenae is the including project's")
    return()
endif()

set(CATINUUM_CATENAE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../catenae" CACHE PATH
    "the catenae checkout catinuum is built on (scripts/fetch_catenae.sh makes one at the pin)")
option(CATINUUM_CHECK_PIN "Stop at configure when the catenae checkout is not at catenae.pin" ON)
get_filename_component(CATINUUM_CATENAE_ROOT "${CATINUUM_CATENAE_ROOT}" ABSOLUTE)
if(NOT EXISTS "${CATINUUM_CATENAE_ROOT}/include/catenae/stage.h")
    message(FATAL_ERROR "catinuum: no catenae checkout at '${CATINUUM_CATENAE_ROOT}': run scripts/fetch_catenae.sh, "
                        "or name one with -DCATINUUM_CATENAE_ROOT=DIR")
endif()

find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${CATINUUM_CATENAE_ROOT}" rev-parse HEAD
                    OUTPUT_VARIABLE _catinuum_at OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET
                    RESULT_VARIABLE _catinuum_git)
endif()
if(NOT _catinuum_git EQUAL 0)
    set(_catinuum_at "unknown (not a git checkout)")
endif()
if(NOT _catinuum_at STREQUAL CATINUUM_CATENAE_PIN)
    if(CATINUUM_CHECK_PIN)
        message(FATAL_ERROR "catinuum: catenae at '${CATINUUM_CATENAE_ROOT}' is at ${_catinuum_at}, not at the pin "
                            "${CATINUUM_CATENAE_PIN} (catenae.pin). Check it out there (scripts/fetch_catenae.sh), "
                            "or configure with -DCATINUUM_CHECK_PIN=OFF to build on it as it is.")
    endif()
    message(WARNING "catinuum: catenae is at ${_catinuum_at}, not at the pin ${CATINUUM_CATENAE_PIN}: "
                    "CATINUUM_CHECK_PIN is off")
else()
    message(STATUS "catinuum: catenae at the pin, ${CATINUUM_CATENAE_PIN}")
endif()

# catenae's test support where catinuum's battery is built, and its warnings as errors, as catinuum
# holds itself to them.
if(CATINUUM_BUILD_TESTS)
    set(CATENAE_TEST_SUPPORT ON CACHE BOOL "" FORCE)
endif()
set(CATENAE_WERROR ON CACHE BOOL "" FORCE)
add_subdirectory("${CATINUUM_CATENAE_ROOT}" catenae)
