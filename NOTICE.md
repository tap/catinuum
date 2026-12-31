# Notices

catinuum has no license yet: it is chosen when catenae's is, and until then there is no license
file and no SPDX line.

catinuum starts fresh and carries no history. This file records every file carried into it from
catenae (`tap/catenae`) and the commit of catenae it came from.

## Carried from catenae

Each was copied from catenae at the commit named and is catinuum's own since. The pitch detector
was designed in catenae, as its decision D75, and moved here on 2026-12-30 (`PLAN.md`, P2).

| In catinuum | From catenae | At | What was changed |
|---|---|---|---|
| `docs/design/yin.md` | `docs/design/yin.md` | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | Its second status paragraph, reworded to be true read here: the header, the requirements and the battery it calls catenae's are catinuum's, and its sketch's commands need a checkout of catenae. On 2026-12-31 its section 17 was added, the five figures the battery read beside its own (`PLAN.md`, P9). Nothing else. |
| `docs/sketches/yin/` | `docs/sketches/yin/`, 28 files | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | A note that opens its `README.md`. Nothing else: its programs build a catenae checkout, which `CATENAE_ROOT` names. |
| `docs/audits/2026-12-26-yin-design.md` | `docs/audits/2026-12-26-yin-design.md` | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | A note that opens it. Nothing else. |
| `requirements/catenae.sgra` | `requirements/catenae.sgra` | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | Nothing: the requirements' grammar, which catinuum's documents import. |
| `.clang-format`, `.clang-tidy`, `.gitignore` | The files of the same names | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | Nothing: catenae's, copied whole. |
| `examples/flush_to_zero.h` | `examples/flush_to_zero.h` | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | Its include guard, `CATINUUM_EXAMPLES_FLUSH_TO_ZERO_H`. Nothing else, as catedyn carried it. |

## Written here from catedyn's and catenae's

These are catinuum's own files, written by hand, that take something of catedyn's (`tap/catedyn`,
at `eb3458563c921f3e0d09fae4729009f2bac6a765`), which took it of catenae's.

| In catinuum | What it takes |
|---|---|
| `CMakeLists.txt`, `cmake/catinuum_catenae.cmake`, `scripts/fetch_catenae.sh` | catedyn's files of the same places (`cmake/catedyn_catenae.cmake`), their names changed: the build over a checkout of catenae at the pin, and the fetch by commit, checked against it. |
| `include/catinuum/namespace.h` | The form of catedyn's `include/catedyn/namespace.h` and of catenae's `tests/consumer/include/outside/namespace.h`: the macros over `CATENAE_CHECKS_NAMESPACE`, with `using catenae::operator|;`. |
| `workshop.toml` | catedyn's, its four tables, with catinuum's names; its `[ceilings]` names catenae alone among the libraries, catinuum compiling no source yet. |
| `tests/CMakeLists.txt`, `tests/link/`, `tests/fixtures/` | The pattern of catedyn's link cases and of catenae's `tests/consumer/` (`link/calls_trim_word.cpp` and its `CMakeLists.txt`): an object at each level linked into a probe at each level, here over a function of the battery's own. The link gate over the detector's image is as catenae's `tests/consumer/` runs `scripts/link_gate.py` on its probe, with the proof on an image that must be refused as catedyn's `bench/CMakeLists.txt` has it; the image itself follows part 2 of the sketch's `yin_main.cpp`. |
| `requirements/strictdoc_config.py` | catenae's, its project's name written again for catinuum. |
| `.github/workflows/ci.yml` | catedyn's legs, their install steps and the Hexagon toolchain's pin, which are catenae's, without its notebooks job. Its StrictDoc step installs as catedyn's `docs.yml` does and exports as catenae's `scripts/build_site.sh` does. |
| `.github/workflows/bench.yml` | catedyn's `bench.yml` whole, its names changed, without the option catinuum has not (a C ABI); its keys, toolchains, counting plugin and plugin-enabled `qemu-hexagon` are catenae's `bench.yml`'s. |
| `bench/CMakeLists.txt`, `bench/README.md` | catedyn's `bench/CMakeLists.txt`: its two functions, a row's and a probe's, its link-stage gate and the gate's proof on an image that must be refused, their names changed. The README's section on the probes and their ceilings follows catedyn's `bench/README.md`. |
| `bench/icount/yin_main.cpp` | The form of catedyn's rows (`bench/icount/gate_main.cpp`: the counted function, the fold, the line a row prints), over the workload of the sketch's `docs/sketches/yin/yin_main.cpp`: its calls, its noise generator and its markers, written again over the library's detector. |
| `bench/probe/yin_probe.cpp` | The form of catedyn's `bench/probe/gate_probe.cpp` and of catenae's probes: the roots, the two builds and the lines the stack probe prints. |
| `examples/CMakeLists.txt` | catedyn's `examples/CMakeLists.txt`, its function and its `TIMEOUT`, their names changed; the rule is catenae's `examples/CMakeLists.txt`'s: an example passes when it prints its `CATENAE_EXAMPLE_DONE` line. |
| `examples/pitch_tables.h` | The form of catedyn's `examples/gate_tables.h` and of catenae's `examples/lowpass_table.h`: a design printed by its designer in hexadecimal, a constant by `from_table()`, in `namespace example`, held to the designer by a test. |
| `examples/pitch.h`, `examples/pitch.cpp` | The form of catenae's `examples/meters.h` and `meters.cpp` (analyzers as taps of one chain, read where a result is ready) and of catedyn's `examples/ducking.h` and `ducking.cpp` (the chains as constants of a header in `namespace example`, a program that plays a signal it makes, checks what it prints and ends on the `CATENAE_EXAMPLE_DONE` line); the chain is the design's section 7's, and the noise is the generator of `bench/icount/yin_main.cpp`. |
| `PLAN.md`, `CLAUDE.md` | The form of catedyn's two, and much of their wording: `PLAN.md`'s sections 3, 5 and 6 (the rules adopted, the build, the legs) are catedyn's `PLAN.md` sections 3, 4 and 6 with catinuum's names, and `CLAUDE.md`'s rules and commands follow catedyn's `CLAUDE.md`. |
