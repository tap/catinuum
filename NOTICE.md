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
| `docs/design/yin.md` | `docs/design/yin.md` | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | Its second status paragraph, reworded to be true read here: the header, the requirements and the battery it calls catenae's are catinuum's, and its sketch's commands need a checkout of catenae. On 2026-12-31 its section 17 was added, the five figures the battery read beside its own (`PLAN.md`, P9), and its section 18, that fixed point is dropped (P10). On 2027-01-01 the second status paragraph took where the sketch is. Nothing else. |
| `docs/sketches/yin/` | `docs/sketches/yin/`, 28 files | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | A note that opens its `README.md`. Nothing else: its programs build a catenae checkout, which `CATENAE_ROOT` names. Removed on 2027-01-01, the detector being finished: `bd4b6f5` is the last commit on `main` that holds it. |
| `docs/audits/2026-12-26-yin-design.md` | `docs/audits/2026-12-26-yin-design.md` | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | A note that opens it, which says where the sketch is. Nothing else. |
| `requirements/catenae.sgra` | `requirements/catenae.sgra` | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | Nothing: the requirements' grammar, which catinuum's documents import. |
| `.clang-format`, `.clang-tidy`, `.gitignore` | The files of the same names | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | Nothing: catenae's, copied whole. |
| `examples/flush_to_zero.h` | `examples/flush_to_zero.h` | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | Its include guard, `CATINUUM_EXAMPLES_FLUSH_TO_ZERO_H`. Nothing else, as catedyn carried it. |
| `guide/theme/santafe.css`, `guide/theme/santafe.js` | `guide/theme/santafe.css`, `santafe.js` | `528ee164133f48bff138c20bc69da7ab097d2fd5`, the pin | Nothing: catenae's guide's theme, copied whole, the same bytes catedyn carries. |

## Written here from catedyn's and catenae's

These are catinuum's own files, written by hand, that take something of catedyn's (`tap/catedyn`,
at `eb3458563c921f3e0d09fae4729009f2bac6a765`), which took it of catenae's.

| In catinuum | What it takes |
|---|---|
| `CMakeLists.txt`, `cmake/catinuum_catenae.cmake`, `scripts/fetch_catenae.sh` | catedyn's files of the same places (`cmake/catedyn_catenae.cmake`), their names changed: the build over a checkout of catenae at the pin, the fetch by commit, checked against it, and the target and the list of the battery's images that the site runs. |
| `include/catinuum/namespace.h` | The form of catedyn's `include/catedyn/namespace.h` and of catenae's `tests/consumer/include/outside/namespace.h`: the macros over `CATENAE_CHECKS_NAMESPACE`, with `using catenae::operator|;`. |
| `workshop.toml` | catedyn's, its four tables, with catinuum's names; its `[ceilings]` names catenae alone among the libraries, catinuum compiling no source yet, and its `[public_surface]` lists `capi` too. |
| `tests/CMakeLists.txt`, `tests/link/`, `tests/fixtures/` | The pattern of catedyn's link cases and of catenae's `tests/consumer/` (`link/calls_trim_word.cpp` and its `CMakeLists.txt`): an object at each level linked into a probe at each level, here over a function of the battery's own. The link gate over the detector's image is as catenae's `tests/consumer/` runs `scripts/link_gate.py` on its probe, with the proof on an image that must be refused as catedyn's `bench/CMakeLists.txt` has it; the image itself follows part 2 of the sketch's `yin_main.cpp`. |
| `requirements/strictdoc_config.py`, `docs/Doxyfile`, `guide/book.toml` | catedyn's, which are catenae's, their project's name, inputs and site path written again for catinuum; the Doxyfile reads no register of assumptions, catinuum having none. |
| `docs/reference.md` | catedyn's `docs/reference.md`, the reference's main page, written again for catinuum's analyzers. |
| `docs/glossary.md`, `guide/src/glossary.md` | The form of catedyn's pair, the rows under an anchor that the guide's page includes, and of the rows of catenae's `docs/contracts/glossary.md`. The three rows are catinuum's own, written from `docs/design/yin.md` and the detector's card. |
| `guide/src/SUMMARY.md`, `guide/src/about.md` | The form of catedyn's `guide/src/SUMMARY.md` and `about.md`, and some of the second's wording: what of catenae's guide a reader is taken to know, and the three steps of a page. |
| `.github/workflows/ci.yml` | catedyn's legs, their install steps and the Hexagon toolchain's pin, which are catenae's, and its notebooks job. |
| `.github/workflows/docs.yml` | catedyn's `docs.yml` whole, its names changed: its pins of mdBook and StrictDoc and its steps are catenae's `.github/workflows/docs.yml`'s, building the site over this tree with catenae's `scripts/build_site.sh`, kept as an artifact and not published. |
| `.github/workflows/bench.yml` | catedyn's `bench.yml` whole, its names changed; its keys, toolchains, counting plugin and plugin-enabled `qemu-hexagon` are catenae's `bench.yml`'s. |
| `bench/CMakeLists.txt`, `bench/README.md` | catedyn's `bench/CMakeLists.txt`: its two functions, a row's and a probe's, its link-stage gate and the gate's proof on an image that must be refused, their names changed. The README's section on the probes and their ceilings follows catedyn's `bench/README.md`. |
| `bench/icount/yin_main.cpp` | The form of catedyn's rows (`bench/icount/gate_main.cpp`: the counted function, the fold, the line a row prints), over the workload of the detector's sketch (`docs/sketches/yin/yin_main.cpp`, carried and since removed, above): its calls, its noise generator and its markers, written again over the library's detector. |
| `bench/probe/yin_probe.cpp` | The form of catedyn's `bench/probe/gate_probe.cpp` and of catenae's probes: the roots, the two builds and the lines the stack probe prints. |
| `examples/CMakeLists.txt` | catedyn's `examples/CMakeLists.txt`, its function and its `TIMEOUT`, their names changed; the rule is catenae's `examples/CMakeLists.txt`'s: an example passes when it prints its `CATENAE_EXAMPLE_DONE` line. |
| `examples/pitch_tables.h` | The form of catedyn's `examples/gate_tables.h` and of catenae's `examples/lowpass_table.h`: a design printed by its designer in hexadecimal, a constant by `from_table()`, in `namespace example`, held to the designer by a test. |
| `examples/pitch.h`, `examples/pitch.cpp` | The form of catenae's `examples/meters.h` and `meters.cpp` (analyzers as taps of one chain, read where a result is ready) and of catedyn's `examples/ducking.h` and `ducking.cpp` (the chains as constants of a header in `namespace example`, a program that plays a signal it makes, checks what it prints and ends on the `CATENAE_EXAMPLE_DONE` line) and of its `dynamics.cpp` (what one would write first, compiled and run beside the library's); the chain is the design's section 7's, and the noise is the generator of `bench/icount/yin_main.cpp`. |
| `capi/CMakeLists.txt`, `capi/exports.map` | catedyn's files of the same names, their names changed and the sources catinuum's one section: the objects over catenae's `capi/catenae_c.cpp`, the shared target, the battery, the C11 consumer and the exports' pin by catenae's `tests/capi/exports_check.cmake`. |
| `capi/catinuum_c.h`, `capi/catinuum_manifest.h`, `capi/exports.txt` | The form of catedyn's `capi/catedyn_c.h`, `catedyn_manifest.h` and `exports.txt`: catenae's `capi/catenae_c_entries.h` expanded over this tree's manifest under its prefix. The rows are catinuum's own. |
| `capi/pitch.cpp` | The form of catenae's `capi/meters.cpp` (analyzers read by rows, an entry a struct with its chain's type and its `shipped()`) and of catedyn's `capi/loudness.cpp` (a maker over a designer's status); the narrowing of a caller's double is catenae's `capi/third_octaves.cpp`'s `single()`. |
| `tests/capi/test_capi.cpp`, `tests/capi/consumer.c` | catedyn's files of the same names: the storage class, the scope that sets flush-to-zero, the tests of the capacities, the counts, the exports' list and the build, and the test that runs every row, their names changed; the tests of storage and buffers that are refused follow catenae's `tests/capi/test_capi.cpp`. The tests of the entries against their chains are catinuum's own. |
| `notebooks/catinuum_py.py` | catedyn's `notebooks/catedyn_py.py`, its names changed and its example catinuum's. |
| `notebooks/pitch.ipynb` | The form of catedyn's and catenae's notebooks: a first cell that installs catenae's `notebooks/figures.py` and loads the bridge, a section a question, figures exported to `guide/src/figures/pitch/`, and cost rows read from `bench/`'s records. Its signals follow catinuum's own battery, over the generator of catenae's `catenae/xorshift.h`; the room is Allen and Berkley's image method (J. Acoust. Soc. Am. 65(4), 1979). |
| `PLAN.md`, `CLAUDE.md` | The form of catedyn's two, and much of their wording: `PLAN.md`'s sections 3, 5 and 6 (the rules adopted, the build, the legs) are catedyn's `PLAN.md` sections 3, 4 and 6 with catinuum's names, and `CLAUDE.md`'s rules and commands follow catedyn's `CLAUDE.md`. |
