# Copyright 2026 Timothy Place
#
# The ratchet's workloads of the pitch detector (CATINUUM_BUILD_BENCH), one binary per scenario,
# catinuum_icount_<scenario>, in icount/ of the build, and its size and stack probes.
# .github/workflows/bench.yml counts each workload on catenae's six keys with catenae's
# scripts/icount.py and gates it against bench/baselines.json, as catenae's ratchet gates its own
# rows and catedyn's gates catedyn's.
if(CATENAE_CHECKS STREQUAL "audit")
    message(FATAL_ERROR "catinuum's bench is built at boundary only, as catenae's is: its counts are the shipping level's")
endif()

# catenae's probe headers, the call markers the callmax_ rows are counted between and the stack
# meter, from the checkout that holds catenae's target; and examples/, for pitch_tables.h, the
# low-pass the example's chains run too.
get_target_property(_catinuum_catenae_root catenae SOURCE_DIR)

add_library(catinuum_bench_support INTERFACE)
target_include_directories(catinuum_bench_support INTERFACE "${_catinuum_catenae_root}/tools/probe"
                                                            "${PROJECT_SOURCE_DIR}/examples")
target_link_libraries(catinuum_bench_support INTERFACE catinuum catenae::test_warnings)

function(catinuum_add_icount scenario source)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "DEFINITIONS")
    set(_target catinuum_icount_${scenario})
    add_executable(${_target} ${source})
    target_compile_definitions(${_target} PRIVATE ${arg_DEFINITIONS})
    target_link_libraries(${_target} PRIVATE catinuum_bench_support)
    set_target_properties(${_target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/icount")
endfunction()

# The detector alone in noise and on a tone, the chain by 4 ahead of it in noise, and that chain's
# worst call in noise that comes again (QEMU keys only), in float: the design's section 11.2. The
# fifth is that worst call where the host's samples are q31, made float at the chain's head.
foreach(_row IN ITEMS yin_f32:0 yin_tone_f32:1 pitch_f32:2 callmax_pitch_f32:3 callmax_pitch_q31:4)
    string(REPLACE ":" ";" _parts "${_row}")
    list(GET _parts 0 _rname)
    list(GET _parts 1 _rid)
    catinuum_add_icount(${_rname} icount/yin_main.cpp DEFINITIONS CATINUUM_YIN_ROW=${_rid})
endforeach()

# --- The size and stack probes -----------------------------------------------------------
# catinuum_probe_<set> (sizes, from its map) and catinuum_stack_<set> (the stack painted and
# bounded), built as catenae's and catedyn's are and measured by catenae's scripts/ceilings.py
# --root over this tree's workshop.toml, whose [ceilings.probes] names the sets and their calls;
# their roots are in catinuum_probe. catenae is compiled with the frames and the call graphs GCC
# writes, which the static worst path reads (bare-metal GCC only, as catenae's: clang has no
# -fcallgraph-info). catinuum compiles no source of its own yet, so it has none to add them to: its
# first compiled source takes the same options here, and its name joins workshop.toml's libraries.
if(CMAKE_SYSTEM_NAME STREQUAL "Generic" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set(_catinuum_stack_info -fstack-usage -fcallgraph-info=su)
    target_compile_options(catenae PRIVATE ${_catinuum_stack_info})
endif()

# A probe that makes a design where it runs reads an expected's value, whose check calls the
# handler: each links catenae's, as catedyn's designers' probes do, so the bench links at any
# optimisation, the unoptimised tree CI configures for its compile database among them. Where the
# compiler proves the check away, in the two builds the Bench job measures, the handler is not kept.
function(catinuum_add_probe set source)
    set(_size catinuum_probe_${set})
    add_executable(${_size} ${source})
    target_compile_definitions(${_size} PRIVATE CATENAE_PROBE_STACK=0)
    target_link_libraries(${_size} PRIVATE catinuum_bench_support catenae::trap_handler)
    target_link_options(${_size} PRIVATE "LINKER:-Map=$<TARGET_FILE:${_size}>.map")

    set(_stack catinuum_stack_${set})
    add_executable(${_stack} ${source})
    target_compile_definitions(${_stack} PRIVATE CATENAE_PROBE_STACK=1)
    target_compile_options(${_stack} PRIVATE ${_catinuum_stack_info})
    target_link_libraries(${_stack} PRIVATE catinuum_bench_support catenae::trap_handler)
endfunction()

# The chain by 4 with its detector's design made at run time.
catinuum_add_probe(yin probe/yin_probe.cpp)

# --- The link-stage gate -----------------------------------------------------------------
# catenae's scripts/link_gate.py over the probe: the chain by 4 in float, its low-pass a table and
# its detector's design made where the image runs, links no routine of software double and no double
# function of the maths library (CTN-YIN-018, over the chain; tests/CMakeLists.txt holds it over the
# detector alone). On the Arm legs alone, as catenae's and catedyn's: where the FPU has double
# precision (the M55) a double product is an instruction and no routine, which the gate cannot see.
# Where double is software the gate's proof is here too, as catedyn's bench has it: the probe built
# again with its low-pass made where it runs, by catenae's designer, is refused, which is why the
# rows and the probe take examples/pitch_tables.h's table. CTest runs them in the Bench job,
# -L link_gate.
if(CMAKE_SYSTEM_NAME STREQUAL "Generic" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME link_gate.YinImageHasNoSoftwareDouble
             COMMAND ${Python3_EXECUTABLE} "${_catinuum_catenae_root}/scripts/link_gate.py"
                     $<TARGET_FILE:catinuum_probe_yin>)
    # The second gate, no heap: catenae's compiled library and the probe's translation unit
    # reference no allocator, read from the symbols each leaves undefined. catinuum has no archive
    # to read yet.
    add_test(NAME link_gate.LibrariesAndProbesReferenceNoAllocator
             COMMAND ${Python3_EXECUTABLE} "${_catinuum_catenae_root}/scripts/link_gate.py" --allocators
                     --nm ${CMAKE_NM} $<TARGET_FILE:catenae> $<TARGET_OBJECTS:catinuum_probe_yin>)
    set_tests_properties(link_gate.YinImageHasNoSoftwareDouble link_gate.LibrariesAndProbesReferenceNoAllocator
                         PROPERTIES LABELS link_gate)
    include(CheckCXXSourceCompiles)
    check_cxx_source_compiles("
#if !(defined(__ARM_FP) && (__ARM_FP & 8))
#error double is software here
#endif
int main() { return 0; }" CATINUUM_HARDWARE_DOUBLE)
    if(NOT CATINUUM_HARDWARE_DOUBLE)
        add_executable(catinuum_gate_low_pass_at_run_time probe/yin_probe.cpp)
        target_compile_definitions(catinuum_gate_low_pass_at_run_time
                                   PRIVATE CATENAE_PROBE_STACK=0 CATINUUM_PROBE_LOW_PASS_AT_RUN_TIME=1)
        target_link_libraries(catinuum_gate_low_pass_at_run_time PRIVATE catinuum_bench_support catenae::trap_handler)
        # The Bench job builds the probes by name, so the gate's image is built with the probe it
        # is the proof for.
        add_dependencies(catinuum_probe_yin catinuum_gate_low_pass_at_run_time)
        add_test(NAME link_gate.ALowPassMadeAtRunTimeLinksSoftwareDouble
                 COMMAND ${Python3_EXECUTABLE} "${_catinuum_catenae_root}/scripts/link_gate.py" --expect-refusal
                         $<TARGET_FILE:catinuum_gate_low_pass_at_run_time>)
        set_tests_properties(link_gate.ALowPassMadeAtRunTimeLinksSoftwareDouble PROPERTIES LABELS link_gate)
    endif()
endif()
