# CLAUDE.md

Guidance for Claude Code when working in this repository.

## What this is

**catinuum**: pitch and time for audio, written on [catenae](https://github.com/tap/catenae):
analyzers that measure a pitch, and processes that change a pitch or a duration. `PLAN.md` is the
specification: its section 1 is what the maintainer decided, its section 2 how catedyn is built, which
is catinuum's by his word (P6), and under its table what the first pull request chose, which is
**not his choice**, its section 3 the rules of catenae's, and its section 7 the roadmap. catenae's `PLAN.md` holds the decisions the library came from (D73, D75).

**The detector is being built**, catinuum's first pull request: YIN, a pitch detector,
`yin<S, Ch, Longest, Hop, Window>` in `float` and `double` (`include/catinuum/yin.h`, its kernel
`detail/yin_kernel.h`), by its design, `docs/design/yin.md`, carried from catenae with its sketch
(`docs/sketches/yin/`) and the record of its readings (`docs/audits/2026-12-26-yin-design.md`); its
requirements are `requirements/yin.sdoc` (CTN-YIN-), its battery an image of its own,
`catinuum_tests_yin`. Where the design says CAT-YIN-nnn, `catenae/yin.h` and `catenae_tests_yin`,
they are CTN-YIN-nnn, `catinuum/yin.h` and `catinuum_tests_yin`. The ratchet's rows and the probe
set, the pages, and fixed point are later pull requests (`PLAN.md` section 7); that the ratchet and
the probe set follow the detector, where the design has them with it, is this pull request's choice
(`PLAN.md` section 2). What a `float` detector links (CTN-YIN-018) is held here, by
catenae's link gate over an image of the detector on the Cortex-M legs.

## How to work here

- **`PLAN.md` section 1 is the maintainer's, and settled.** Do not reopen a row; if something
  cannot be built as worded, stop and report.
- **`PLAN.md` section 2's rows are his, by P6**: catinuum is built as catedyn is. What stands
  under its table is the first pull request's choice, not his, and stands until he says otherwise.
  Nothing is worded as the maintainer's choice that he has not made: a new row of section 1 comes
  from his own words, with its date.
- **Only catenae's public surface.** No `catenae/detail/` header, no `catenae::detail` name and
  none of catenae's namespace macros anywhere in the tree (`check_detail.py --root .`). A need for
  one is a finding raised in catenae, not a workaround here.
- **catenae is the checkout at the pin**, `catenae.pin`, beside this tree or where
  `CATINUUM_CATENAE_ROOT` names it. It is never edited from here.
- **The sketch is throwaway evidence.** `docs/sketches/yin/` is not library code, and nothing is
  copied from it unread.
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

mkdir -p build-docs/cited/catenae                    # StrictDoc's own reading of the requirements,
cp ../catenae/requirements/*.sdoc ../catenae/requirements/*.sgra build-docs/cited/catenae/
strictdoc export --config requirements/strictdoc_config.py --formats html \
    --output-dir build-docs/strictdoc requirements build-docs/cited   # 0.33.0, catenae's pin
```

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
`.github/workflows/ci.yml` runs every leg, each at both levels, with a nightly against catenae's
`main`. There is no site yet, and no `docs.yml`: catenae's `scripts/build_site.sh` needs a guide and
a Doxyfile, which come with the pages; until then the checks job runs StrictDoc's export alone.

## Where things are

`include/catinuum/` the library (`catinuum.h` every public header, `namespace.h` the macros that
open its namespace); `tests/` the battery, with `tests/compile_fail/`, `tests/link/` and
`tests/fixtures/`;
`requirements/` the StrictDoc documents, with catenae's grammar and catinuum's configuration;
`docs/design/` the designs a stage or an analyzer is written from, `docs/audits/` their readings,
`docs/sketches/` throwaway evidence; `cmake/catinuum_catenae.cmake` how catenae is found and held
to the pin, `scripts/fetch_catenae.sh` what fetches it; `workshop.toml` the names catenae's source
checks read this tree by; `NOTICE.md` what was carried from catenae, and the commit of each.
