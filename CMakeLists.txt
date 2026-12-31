# Copyright 2026 Timothy Place
#
# catinuum's build: the library over catenae's targets, catenae taken from a checkout at the pin
# (cmake/catinuum_catenae.cmake), and its battery made with the test support catenae offers
# (catenae's cmake/catenae_testing.cmake): its image, the compile-fail cases and the link cases at
# the two check levels; the examples' programs; its C ABI, under the prefix catinuum_c_; and the
# ratchet's workloads and the probes (bench/).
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
