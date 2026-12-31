# Copyright 2026 Timothy Place
#
# catinuum's C ABI: capi/catinuum_manifest.h expanded by catenae's machinery under the prefix
# catinuum_c_, a notebook's section a definitions file here, and catenae's capi/catenae_c.cpp
# compiled for this manifest as the library's own five functions. They compile on every leg that
# builds them, so every target's sizes are checked against the manifest's capacities. On a host they
# are also the shared target, catinuum_c, that the battery and the notebooks load: it exports the
# manifest's functions and nothing else, which capi.TheSharedTargetExportsTheManifest pins.
enable_language(C)

set(_catenae_capi "${CATINUUM_CATENAE_ROOT}/capi")
add_library(catinuum_c_objects OBJECT pitch.cpp "${_catenae_capi}/catenae_c.cpp")
target_include_directories(catinuum_c_objects PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${_catenae_capi}"
                           PRIVATE "${PROJECT_SOURCE_DIR}/examples")
# The numbers are the battery's: contraction off, as the compiled core and the battery are.
target_link_libraries(catinuum_c_objects PUBLIC catinuum
                      PRIVATE catenae::test_warnings catenae::contraction)
target_compile_definitions(catinuum_c_objects PRIVATE CATENAE_C_BUILDING_SHARED "CATENAE_C_HEADER=\"catinuum_c.h\""
                                                      CATENAE_C_LIBRARY_PREFIX=catinuum_c_
                                                      CATENAE_C_LIBRARY_MANIFEST=CATINUUM_C_MANIFEST
                                                      "CATENAE_C_LIBRARY_NAME=\"catinuum\"")
set_target_properties(catinuum_c_objects PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden
                                                    VISIBILITY_INLINES_HIDDEN ON)
if(NOT MSVC)
    target_compile_options(catinuum_c_objects PRIVATE -ffunction-sections -fdata-sections)
endif()

if(NOT CMAKE_CROSSCOMPILING)
    add_library(catinuum_c SHARED)
    target_link_libraries(catinuum_c PRIVATE catinuum_c_objects catinuum catenae::trap_handler)
    set_target_properties(catinuum_c PROPERTIES POSITION_INDEPENDENT_CODE ON)
    # Only the manifest's functions leave the library, whatever the static libraries it links hold.
    if(APPLE)
        target_link_options(catinuum_c PRIVATE "LINKER:-exported_symbol,_catinuum_c_*")
    elseif(NOT WIN32)
        target_link_options(catinuum_c PRIVATE "LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/exports.map")
        set_property(TARGET catinuum_c APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/exports.map")
    endif()
endif()

# The C ABI's battery, on a host: its own tests against the shared target, a C11 consumer, and
# the symbol pin on Linux, where `nm -D` reads the dynamic symbols.
if(NOT CMAKE_CROSSCOMPILING AND CATINUUM_BUILD_TESTS)
    include(GoogleTest) # gtest_discover_tests' script is a variable of the directory that includes it
    catenae_add_test_image(catinuum_capi_tests SOURCES "${PROJECT_SOURCE_DIR}/tests/capi/test_capi.cpp" OWN_HANDLER
                           LABELS capi)
    target_include_directories(catinuum_capi_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${_catenae_capi}"
                                                          "${PROJECT_SOURCE_DIR}/examples")
    # The battery runs a chain itself beside the shared target, so it links a handler of its own.
    target_link_libraries(catinuum_capi_tests PRIVATE catinuum_c catinuum catenae::trap_handler)
    target_compile_definitions(catinuum_capi_tests PRIVATE CATENAE_C_USING_SHARED
                               "CATINUUM_C_EXPORTS_FILE=\"${CMAKE_CURRENT_SOURCE_DIR}/exports.txt\"")
    add_executable(catinuum_capi_consumer "${PROJECT_SOURCE_DIR}/tests/capi/consumer.c")
    set_target_properties(catinuum_capi_consumer PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_include_directories(catinuum_capi_consumer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${_catenae_capi}")
    target_compile_definitions(catinuum_capi_consumer PRIVATE CATENAE_C_USING_SHARED)
    target_link_libraries(catinuum_capi_consumer PRIVATE catinuum_c)
    if(MSVC)
        target_compile_options(catinuum_capi_consumer PRIVATE /W4 /WX)
    else()
        target_compile_options(catinuum_capi_consumer PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(NAME capi.AC11ConsumerRunsAnEntry COMMAND catinuum_capi_consumer)
    set_tests_properties(capi.AC11ConsumerRunsAnEntry PROPERTIES PASS_REGULAR_EXPRESSION "CATINUUM_C_CONSUMER ok=1"
                                                                 LABELS capi)
    if(WIN32)
        # The tests find the DLL beside them: discovery runs them at build time.
        foreach(_t catinuum_capi_tests catinuum_capi_consumer)
            add_custom_command(TARGET ${_t} PRE_LINK COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                               "$<TARGET_FILE:catinuum_c>" "$<TARGET_FILE_DIR:${_t}>")
        endforeach()
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_NM)
        add_test(NAME capi.TheSharedTargetExportsTheManifest
                 COMMAND "${CMAKE_COMMAND}" "-DNM=${CMAKE_NM}" "-DLIBRARY=$<TARGET_FILE:catinuum_c>"
                         "-DEXPORTS=${CMAKE_CURRENT_SOURCE_DIR}/exports.txt" -P
                         "${CATINUUM_CATENAE_ROOT}/tests/capi/exports_check.cmake")
        set_tests_properties(capi.TheSharedTargetExportsTheManifest PROPERTIES LABELS capi)
    endif()
endif()
