# Copyright 2026 Timothy Place
#
# catinuum's build: the library over catenae's targets, catenae taken from a checkout at the pin
# (cmake/catinuum_catenae.cmake), and its battery made with the test support catenae offers
# (catenae's cmake/catenae_testing.cmake): its image, the compile-fail cases and the link cases at
# the two check levels; the examples' programs; its C ABI, under the prefix catinuum_c_; the
# ratchet's workloads and the probes (bench/); and the list of the battery's images the site runs.
cmake_minimum_required(VERSION 3.25)
project(catinuum VERSION 0.0.0 LANGUAGES CXX)

option(CATINUUM_BUILD_TESTS "Build catinuum's battery" ${PROJECT_IS_TOP_LEVEL})
option(CATINUUM_BUILD_EXAMPLES "Build the examples' programs, and run them with the battery" ${PROJECT_IS_TOP_LEVEL})
option(CATINUUM_BUILD_CAPI "Build the C ABI from capi/catinuum_manifest.h, and its shared target on a host"
       ${PROJECT_IS_TOP_LEVEL})
option(CATINUUM_BUILD_BENCH "Build the ratchet's workloads and the size and stack probes (bench/)" OFF)

# The standard and the flags, as catenae's own build has them: no exceptions and no RTTI anywhere,
# the test framework included.
if(PROJECT_IS_TOP_LEVEL)
    set(CATENAE_CXX_STANDARD 17 CACHE STRING "C++ standard: 17, 20 or 23")
    set(CMAKE_CXX_STANDARD ${CATENAE_CXX_STANDARD})
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    if(MSVC)
        string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
        add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/EHs-c-;/GR->")
        add_compile_definitions(_HAS_EXCEPTIONS=0)
    else()
        add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti>")
    endif()
endif()

include(cmake/catinuum_catenae.cmake)

# The library: its headers. catinuum compiles no source yet, the detector being a header whose
# designer is a constant expression, so `catinuum` is an interface library: include/ and catenae.
# Its first compiled source makes it a static library over catinuum_headers, built with catenae's
# library warnings, no exceptions and contraction off, as catenae's own core is.
add_library(catinuum_headers INTERFACE)
target_include_directories(catinuum_headers INTERFACE "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>")

add_library(catinuum INTERFACE)
add_library(catinuum::catinuum ALIAS catinuum)
target_link_libraries(catinuum INTERFACE catenae::catenae catinuum_headers)

if(CATINUUM_BUILD_TESTS OR CATINUUM_BUILD_EXAMPLES OR CATINUUM_BUILD_BENCH)
    enable_testing()
endif()
if(CATINUUM_BUILD_TESTS)
    add_subdirectory(tests)
endif()
if(CATINUUM_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
if(CATINUUM_BUILD_CAPI)
    add_subdirectory(capi)
endif()
if(CATINUUM_BUILD_BENCH)
    add_subdirectory(bench)
endif()

# Every hosted battery image, built by one target, catinuum_test_images, and listed one path to a
# line in catinuum_test_images.txt: the site's requirement pages report the results of the tests that
# cite them, whichever image holds them (catenae's scripts/build_site.sh, the docs job), as catenae's
# own and catedyn's.
get_property(_catinuum_images GLOBAL PROPERTY CATENAE_TEST_IMAGES)
if(_catinuum_images AND NOT CMAKE_CROSSCOMPILING)
    add_custom_target(catinuum_test_images)
    add_dependencies(catinuum_test_images ${_catinuum_images})
    set(_catinuum_paths "")
    foreach(_image IN LISTS _catinuum_images)
        string(APPEND _catinuum_paths "$<TARGET_FILE:${_image}>\n")
    endforeach()
    get_property(_catinuum_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(_catinuum_multi_config)
        file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/catinuum_test_images.txt"
             CONTENT "${_catinuum_paths}")
    else()
        file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/catinuum_test_images.txt" CONTENT "${_catinuum_paths}")
    endif()
endif()
