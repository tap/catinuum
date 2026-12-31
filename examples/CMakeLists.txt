# Copyright 2026 Timothy Place
#
# The examples' programs (NOTICE.md): the build compiles them and CTest runs them. An example passes
# when it exits 0 and prints its CATENAE_EXAMPLE_DONE line (the bare-metal legs judge the text,
# since semihosting does not reliably carry an exit code). An example that runs longer than the
# default 120 s on the slowest emulated leg (the Cortex-M4's soft float) names its own limit with
# TIMEOUT.
function(catinuum_add_example name)
    cmake_parse_arguments(ARG "" "TIMEOUT" "" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 120)
    endif()
    add_executable(catinuum_example_${name} ${name}.cpp)
    target_include_directories(catinuum_example_${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(catinuum_example_${name} PRIVATE catinuum catenae::trap_handler catenae::test_warnings)
    add_test(NAME example.${name} COMMAND catinuum_example_${name})
    set_tests_properties(example.${name} PROPERTIES PASS_REGULAR_EXPRESSION "CATENAE_EXAMPLE_DONE ok=1" TIMEOUT ${ARG_TIMEOUT})
endfunction()

catinuum_add_example(pitch)
