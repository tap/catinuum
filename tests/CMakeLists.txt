# Copyright 2026 Timothy Place
#
# catinuum's battery, each image made by catenae_add_test_image() of catenae's
# cmake/catenae_testing.cmake: hosted, an image's tests are registered one by one; on the
# bare-metal legs each image is one CTest test judged on what it prints.

# The pitch detector, YIN, an image of its own, as each stage's is: the generic checks of an
# analyzer, its promises and its pins, the detector against a model written again in double
# (test_yin.cpp); what it reads of steady and moving tones behind the chain, and its range and
# levels (test_yin_accuracy.cpp); and the limits its design measured, of signals
# (test_yin_limits.cpp), of notes that change and end (test_yin_limits_notes.cpp) and of rooms
# (test_yin_limits_rooms.cpp). With them, the low-pass the example's chains, the ratchet's rows and
# the probe set `yin` take as a table, examples/pitch_tables.h, against catenae's designer
# (test_pitch_tables.cpp), and the example's chains for a fixed-point host against its float chains
# (test_pitch_example.cpp).
catenae_add_test_image(catinuum_tests_yin
    SOURCES
        test_pitch_example.cpp
        test_pitch_tables.cpp
        test_yin.cpp
        test_yin_accuracy.cpp
        test_yin_limits.cpp
        test_yin_limits_notes.cpp
        test_yin_limits_rooms.cpp)
target_link_libraries(catinuum_tests_yin PRIVATE catinuum)
target_include_directories(catinuum_tests_yin PRIVATE ../examples)

# What must not compile: every source of compile_fail/, the detector's cases yin_*.cpp, each with
# its "// Expect: " line and its control in the ordinary build.
catenae_add_compile_fail_cases(catinuum DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/compile_fail" LINK_LIBRARIES catinuum)

# What must and must not link: a function in catinuum's namespace, compiled at each level, into a
# probe at each level. catinuum compiles no source of its own yet, so the function is the battery's
# (fixtures/catinuum_fixtures/level_word.cpp, a fixture and no test) and what the cases hold is
# include/catinuum/namespace.h: a name it opens carries the check level. The library's first
# compiled source takes the fixture's place, as catedyn's designers stand in its cases.
add_library(catinuum_fixtures INTERFACE)
target_include_directories(catinuum_fixtures INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
foreach(_level IN ITEMS boundary audit)
    add_library(catinuum_at_${_level} OBJECT EXCLUDE_FROM_ALL fixtures/catinuum_fixtures/level_word.cpp)
    target_link_libraries(catinuum_at_${_level} PRIVATE catenae_link_headers_${_level} catinuum_headers catinuum_fixtures
                                                        catenae::library_warnings catenae::no_exceptions
                                                        catenae::contraction)
endforeach()
foreach(_object IN ITEMS boundary audit)
    foreach(_image IN ITEMS boundary audit)
        # The name a probe at one level misses in an object at the other: GNU ld, lld and ld64 print
        # the demangled name, MSVC's linker the decorated one too.
        set(_missing "catinuum::${_image}::link_fixture::level_word|level_word@link_fixture@${_image}@catinuum")
        set(_expect)
        if(NOT _object STREQUAL _image)
            set(_expect EXPECT "${_missing}")
        endif()
        catenae_add_link_case(catinuum_link_${_object}_into_${_image}
                              SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/link/calls_level_word.cpp" LEVEL ${_image}
                              LINK_LIBRARIES catinuum_headers catinuum_fixtures catinuum_at_${_object} ${_expect}
                              NAME link.catinuum.${_object}_into_${_image})
    endforeach()
endforeach()

# What a float detector links (CTN-YIN-018): catenae's scripts/link_gate.py over an image of the
# detector alone whose design is made at run time (link/yin_made_at_run_time.cpp), asked twice: for
# a routine of software double or a double function of the maths library, and for the maths library
# in either precision. On the Arm legs alone, as catenae's gates and catedyn's are: where the FPU
# has double precision (the M55) a double's arithmetic is an instruction and no routine, which the
# gate cannot see. Where double is software the same image in double is refused, the gate's proof on
# this tree: it reads the detector's path where it is.
#
# The design's own gate, link_gate.YinImageHasNoSoftwareDouble, is over the probe set `yin`, the
# chain by 4 (its section 11.2), and is the bench's (bench/CMakeLists.txt, in the Bench job). These
# stay beside it: they read the detector alone on every Cortex-M leg of the battery, ask for the
# maths library too, and hold the gate's proof.
if(CMAKE_SYSTEM_NAME STREQUAL "Generic" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    get_target_property(_catinuum_catenae_root catenae SOURCE_DIR)
    set(_catinuum_link_gate ${Python3_EXECUTABLE} "${_catinuum_catenae_root}/scripts/link_gate.py")
    add_executable(catinuum_gate_yin link/yin_made_at_run_time.cpp)
    target_link_libraries(catinuum_gate_yin PRIVATE catinuum catenae::trap_handler catenae::test_warnings)
    add_test(NAME link_gate.YinDetectorHasNoSoftwareDouble
             COMMAND ${_catinuum_link_gate} $<TARGET_FILE:catinuum_gate_yin>)
    add_test(NAME link_gate.YinDetectorLinksNoMathsLibrary
             COMMAND ${_catinuum_link_gate} --maths $<TARGET_FILE:catinuum_gate_yin>)
    include(CheckCXXSourceCompiles)
    check_cxx_source_compiles("
#if !(defined(__ARM_FP) && (__ARM_FP & 8))
#error double is software here
#endif
int main() { return 0; }" CATINUUM_HARDWARE_DOUBLE)
    if(NOT CATINUUM_HARDWARE_DOUBLE)
        add_executable(catinuum_gate_yin_double link/yin_made_at_run_time.cpp)
        target_compile_definitions(catinuum_gate_yin_double PRIVATE CATINUUM_GATE_SAMPLE=double)
        target_link_libraries(catinuum_gate_yin_double PRIVATE catinuum catenae::trap_handler catenae::test_warnings)
        add_test(NAME link_gate.ADoubleDetectorLinksSoftwareDouble
                 COMMAND ${_catinuum_link_gate} --expect-refusal $<TARGET_FILE:catinuum_gate_yin_double>)
        set_tests_properties(link_gate.ADoubleDetectorLinksSoftwareDouble PROPERTIES LABELS link_gate)
    endif()
    set_tests_properties(link_gate.YinDetectorHasNoSoftwareDouble link_gate.YinDetectorLinksNoMathsLibrary
                         PROPERTIES LABELS link_gate)
endif()
