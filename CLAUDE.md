# CLAUDE.md

Guidance for Claude Code when working in this repository.

## What this is

**catinuum**: pitch and time for audio, a companion library built on
[catenae](https://github.com/tap/catenae): analyzers that measure a pitch, and processes that change
a pitch or a duration. `PLAN.md` is the specification: its section 1 is what the maintainer decided,
its section 2 how catedyn is built, which is catinuum's by his word (P6), and under its table what
its pull requests chose, which is **not his choice**, its section 3 the rules of catenae's, and its
section 7 the roadmap. catenae's `PLAN.md` holds the decisions the library came from (D73, D75).

**The detector is built**, catinuum's first pull request: YIN, a pitch detector,
`yin<S, Ch, Longest, Hop, Window>` in `float` and `double` (`include/catinuum/yin.h`, its kernel
`detail/yin_kernel.h`), by its design, `docs/design/yin.md`, carried from catenae with its sketch
(gone since the detector was finished; `bd4b6f5` is the last commit on `main` that holds
`docs/sketches/yin/`) and the record of its readings (`docs/audits/2026-12-26-yin-design.md`); its
requirements are `requirements/yin.sdoc` (CTN-YIN-), its battery an image of its own,
`catinuum_tests_yin`. Where the design says CAT-YIN-nnn, `catenae/yin.h` and `catenae_tests_yin`,
they are CTN-YIN-nnn, `catinuum/yin.h` and `catinuum_tests_yin`. That the ratchet and the probe
set follow the detector, where the design has them with it, is that pull request's choice
(`PLAN.md` section 2). What a `float` detector links (CTN-YIN-018) is held there, by catenae's
link gate over an image of the detector on the Cortex-M legs.

**The ratchet's rows and the probe set are the second** (`bench/`, the design's section 11.2):
`bench/icount/yin_main.cpp`, the rows `yin_f32`, `yin_tone_f32`, `pitch_f32`,
`callmax_pitch_f32` and, since fixed point was dropped, `callmax_pitch_q31`; the probe set `yin` (`bench/probe/yin_probe.cpp`), the chain by 4 with its
detector's design made at run time, and `link_gate.YinImageHasNoSoftwareDouble` over it, with the
gate's proof, the same probe with its low-pass made at run time, refused; the
chain's low-pass a table both run (`examples/pitch_tables.h` since the third, checked by
`tests/test_pitch_tables.cpp`); and `.github/workflows/bench.yml`, catedyn's with catinuum's
names. `bench/README.md` says what each row runs. **A baseline or a ceiling is never typed in or
taken from a local run**: `bench/baselines.json` and `bench/ceilings.json` are copied from the
artifacts of the Bench run that measured them, and `bench/README.md` names the run. What that pull
request chose is under `PLAN.md` section 2's table too.

**The pages are the third, written** (the design's section 11.2), built in parts; fixed point is
dropped (`PLAN.md`, P10: a fixed-point host converts to `float` at the head of the chain,
`example::fixed_pitch_by<S, Factor>`, counted by `callmax_pitch_q31`). The example is written: `examples/pitch.h`, the chain
ahead of the detector as one variable template over its five factors, `example::pitch_by<Factor>`
(`sanitize | iir_down_by | butterworth | tap{rms_meter} | tap{detector}`), the factor a host's rate
takes (`factor_at()`) and a period as hertz (`hertz()`); and `examples/pitch.cpp`, a host that picks
the chain for its rate by two function pointers and, in callbacks of 48 frames, reads the detector
and the meter where a result is ready, over a tone, noise and silence at five rates; before them
what one would write first, the lag of a window's least difference at 48 kHz (`naive_period()`),
which reads the tone at a fifth of its pitch, and after them a design made at run time and set
between calls (`for_a_voice()`). CTest runs it
on every leg (`example.pitch`), judged by its `CATENAE_EXAMPLE_DONE ok=1` line. An example is
written in the shortest forms the library has, names no decision and no section of a plan, and
includes `flush_to_zero.h` where its chain has a recursive stage. The C ABI is written too
(`capi/`, catenae's machinery over `capi/catinuum_manifest.h` under the prefix `catinuum_c_`): the
section `pitch` (`capi/pitch.cpp`), the example's chain at each factor (`pitch_by_2` to
`pitch_by_16`), the chain by 4 without `sanitize` (`pitch_unsanitized`) and without its low-pass
(`pitch_unfiltered`), each read by `period`, `aperiodicity`, `results` and `level`, and the detector
alone (`detector`), made from a spec's numbers by `make`, with `lags` beside its
result; the shared target `catinuum_c`, whose 78 exports `capi/exports.txt` pins; its battery
(`tests/capi/test_capi.cpp`, each entry against its chain bit for bit, and the C11 `consumer.c`),
which cites catenae's CAT-CAPI-001 to 007; and `notebooks/catinuum_py.py`, which loads it through
catenae's bridge. The notebook is written, `notebooks/pitch.ipynb`: the Pitch page's measurement
record, over every entry of the manifest, and the source of its five figures,
`guide/src/figures/pitch/`, which its execution writes and nothing else does. Its tones with
the low-pass and without, its tone with a NaN, its sung lines, room and changes of note are the
battery's, drawn again from the same xorshift, so a change to those tests' signals changes it too.
CI's notebooks job executes it again and compares. A row added to the manifest is added to
`capi/exports.txt` and run by the battery in the same change. The site's
scaffold is written too: `guide/`, an mdBook as catenae's is (`book.toml`, catenae's theme, and
under `src/` the About page, the chapter Pitch and the Glossary),
`docs/glossary.md`, the three rows the guide's Glossary prints (*lag*, *period*, *aperiodicity*),
`docs/Doxyfile` and `docs/reference.md`, the reference and its main page, and
`.github/workflows/docs.yml`, which builds the site by catenae's `scripts/build_site.sh` and keeps
it as the run's artifact. A word the pages use in a fixed sense beyond catenae's gets its row in
`docs/glossary.md` in the change that brings it, and a chapter is written by a spawned agent on the
Fable model (catenae's D53). The chapter is written, `guide/src/pitch.md`: catenae's three steps,
then what the detector does not do. Every listing is an anchor of `examples/pitch.h` or `pitch.cpp`,
and every number is the notebook's, a record's of `bench/` or a requirement's, so a change to one
of those is a change to the page. What each part of that pull request chose is under `PLAN.md` section
2's table, in its own list.

## How to work here

- **`PLAN.md` section 1 is the maintainer's, and settled.** Do not reopen a row; if something
  cannot be built as worded, stop and report.
- **`PLAN.md` section 2's rows are his, by P6**: catinuum is built as catedyn is. What stands
  under its table is a pull request's choice, not his, and stands until he says otherwise.
  Nothing is worded as the maintainer's choice that he has not made: a new row of section 1 comes
  from his own words, with its date.
- **Only catenae's public surface.** No `catenae/detail/` header, no `catenae::detail` name and
  none of catenae's namespace macros anywhere in the tree (`check_detail.py --root .`). A need for
  one is a finding raised in catenae, not a workaround here.
- **catenae is the checkout at the pin**, `catenae.pin`, beside this tree or where
  `CATINUUM_CATENAE_ROOT` names it. It is never edited from here.
- **A sketch is throwaway evidence.** What is under `docs/sketches/` is not library code, nothing is
  copied from it unread, and it goes with its design's last pull request. There is none now.
- **A measured number is quoted with the command that reproduces it**, and never typed in.
- catenae's `CLAUDE.md` rules on prose, layout, naming, requirements and the guide hold here:
  strict C++17 that is clean at 20 and 23, no exceptions, no RTTI, no heap, include guards
  `CATINUUM_<PATH>_<FILE>_H`, `STYLE.md`'s layout, the glossary's words (a length in frames, a
  buffer, a segment, a design, a spec, a chunk), a header comment of at most 72 lines, warnings as
  errors. The banner is `Copyright 2026 Timothy Place`, with no license file and no identifier.

## Git

- Commit messages follow the log: a one-line subject, then a body in plain sentences.
- `main` was seeded with `README.md` and `NOTICE.md`, the one push the maintainer allowed
  (`PLAN.md`, P5). After it a change reaches `main` through a pull request whose CI gate passed,
  and nothing is pushed to `main` itself: catedyn's rule, and catinuum's (`PLAN.md`, P6 and O10).
- Push only when told, and never open a pull request unless asked.

## Build and test

```sh
scripts/fetch_catenae.sh                         # catenae at the pin, into ../catenae
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # -DCATENAE_CHECKS=audit, -DCATENAE_CXX_STANDARD=20
cmake --build build                              # -DCATINUUM_CATENAE_ROOT=DIR for another checkout
ctest --test-dir build --output-on-failure       # -DCATINUUM_CHECK_PIN=OFF off the pin

C=../catenae/scripts
python3 $C/check_guards.py --root .
python3 $C/check_layout.py --root .                  # --fix makes the layout, then clang-format-18
python3 $C/check_umbrella.py --root .
python3 $C/check_detail.py --root .
python3 $C/check_budgets.py --root .
python3 $C/check_requirements.py --root . --checkout CAT=../catenae
python3 $C/check_naming.py -p build-clang --root .   # with a Clang compile database: CXX=clang++-18
python3 $C/check_shifts.py -p build-clang --root .   # and -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
clang-format-18 --dry-run --Werror FILE...           # every .h and .cpp but docs/sketches/
clang-tidy-18 -p build-clang --quiet --warnings-as-errors='*' FILE
python3 $C/ceilings.py docs --root . --check         # bench/README.md's table is bench/ceilings.json's

cmake --build build --target catinuum_test_images    # the site: mdbook 0.4.40, doxygen and
CATENAE_TESTS="$(cat build/catinuum_test_images.txt)" \
    ../catenae/scripts/build_site.sh .               # strictdoc 0.33.0 (catenae's pin) on PATH
```

The site is built into `build-docs/site`: the guide at its root, the reference under `api/` and
the requirements under `requirements/`, catenae's beside catinuum's under
`requirements/cited/catenae/`, with every warning an error and every link inside the site checked.
With `CATENAE_TESTS` each requirement's page lists the results of the tests that cite it; without
it the site is built all the same. The script reads catenae's requirements from the checkout
`workshop.toml` names, `../catenae`, whatever `CATINUUM_CATENAE_ROOT` says, so that checkout is at
the pin. `check_budgets.py` holds each page of `guide/src/` to 1,700 words, and `check_detail.py`
reads the pages' fenced code.

The library is headers alone, so the target `catinuum` is an interface library; its first compiled
source makes it a static one (`CMakeLists.txt`). The battery is built with the test support catenae
offers (its `cmake/catenae_testing.cmake`): `catenae_add_test_image` for an image, every source of
`tests/compile_fail/` a case that must not compile (`ctest -L compile_fail`), and the link cases of
`tests/link/` (`ctest -L link`), a function of catinuum's namespace
(`tests/fixtures/catinuum_fixtures/level_word.cpp`) built at each check level and linked into a
probe at each. Every `.cpp` directly under `tests/link/` or `tests/compile_fail/` is a test to the
trace, named for the file and citing a requirement in its opening comment, so a fixture lives
under `tests/fixtures/`. The check level is catenae's `CATENAE_CHECKS`, `boundary` or `audit`, each
a build tree of its own.

The cross legs take catenae's toolchain files:
`-DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake` (with `-DCATENAE_M4_FPU=ON` for
the M4F), `arm-cortex-m33-mps2.cmake`, `arm-cortex-m55-mps3.cmake`, `-DCMAKE_BUILD_TYPE=MinSizeRel`;
Hexagon by catenae's `scripts/fetch_hexagon_toolchain.sh` and `cmake/hexagon-linux-musl.cmake`.
On the Cortex-M legs the build makes `catinuum_gate_yin`, a `float` detector whose design is made
at run time (`tests/link/yin_made_at_run_time.cpp`), and `ctest -L link_gate` runs catenae's
`scripts/link_gate.py` over it: no software double, no maths library, and, where double is
software (the M4, the M4F, the M33), the same image in `double` refused.

The examples' programs (`examples/CMakeLists.txt`, `catinuum_add_example(name)`) are built with the
battery by default, `CATINUUM_BUILD_EXAMPLES`, and CTest runs each as `example.<name>`
(`ctest -R '^example\.'`), on the cross legs under the emulator; one that runs past 120 s on the
soft-float M4 names its own `TIMEOUT`.

The C ABI is built by default too, `CATINUUM_BUILD_CAPI`: its objects on every target, where each
entry's sizes are held to the manifest's capacities, and on a host the shared target `catinuum_c`
(`build/capi/libcatinuum_c.so` on Linux), with its battery, the C11 consumer and, on Linux, the pin
of its exports (`ctest -L capi`). From Python, with catenae's `notebooks/` and this tree's on the
path and numpy installed, `import catinuum_py as catinuum; lib = catinuum.load()`.

The notebook is run by catenae's `scripts/notebooks.py` over this tree, in catenae's pinned
environment; `CATINUUM_C_LIBRARY` names a shared target built elsewhere than `build/capi`:

```sh
pip install -r ../catenae/notebooks/requirements.txt   # the notebooks' pinned environment, with fonts-inter
python3 ../catenae/scripts/notebooks.py --root . check   # each re-executed against build/capi
python3 ../catenae/scripts/notebooks.py --root . execute NAME   # after a change a notebook measures
```

The bench is `-DCATINUUM_BUILD_BENCH=ON` (with `-DCATINUUM_BUILD_TESTS=OFF`,
`-DCATINUUM_BUILD_EXAMPLES=OFF` and `-DCATINUUM_BUILD_CAPI=OFF` where only it is wanted), at
`boundary` alone, Release for the rows and MinSizeRel for the probes; the compile database the
checks read is configured with it on, so clang-tidy and the naming check read `examples/` and
`bench/`:

```sh
python3 $C/icount.py --key host --build-dir build-bench/bench/icount --prefix catinuum_icount_ \
    --baselines bench/baselines.json                 # valgrind; a QEMU key takes --plugin too
python3 $C/ceilings.py measure --root . --key m4f --build-dir build-size   # the probes, on a QEMU key
ctest --test-dir build-size -L link_gate             # on an Arm key
```

`.github/workflows/ci.yml` runs every leg, each at both levels and with the examples and the C ABI,
with a nightly against catenae's `main`, and executes the notebook again;
`.github/workflows/bench.yml` counts the rows on catenae's six keys and measures the probes on the
five under QEMU; `.github/workflows/docs.yml` builds the battery's images and the site on every run
and keeps the site as its artifact, unpublished, its gate `Docs gate`.

## Where things are

`include/catinuum/` the library (`catinuum.h` every public header, `namespace.h` the macros that
open its namespace); `tests/` the battery, with `tests/compile_fail/`, `tests/link/` and
`tests/fixtures/`; `examples/` what the pages include, each program run by CTest, with the tables
the bench's rows and probes run too (`pitch_tables.h`); `capi/` the C ABI (the manifest, the C
header, a definitions file a section, the exports' list and the version script), `tests/capi/` its
battery and `notebooks/` the executed notebook and the bridge that loads it, the figures it draws in
`guide/src/figures/pitch/`; `bench/` the harness's workloads (`icount/`), probes (`probe/`) and
records, with `bench/README.md`; `requirements/` the StrictDoc documents, with catenae's grammar and
catinuum's configuration; `guide/` the mdBook source (`guide/src/` its pages, `guide/theme/`
catenae's theme), `docs/Doxyfile` the reference's, over the headers, `docs/reference.md` and
`docs/glossary.md`; `docs/design/` the designs a stage or an analyzer is written from,
`docs/audits/` their readings, `docs/sketches/` throwaway evidence while there is any;
`cmake/catinuum_catenae.cmake` how catenae is found and held to the pin, `scripts/fetch_catenae.sh` what fetches it;
`workshop.toml` the names catenae's source checks read this tree by; `NOTICE.md` what was carried
from catenae, and the commit of each.
