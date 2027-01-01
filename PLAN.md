# catinuum: the plan

catinuum is pitch and time for audio, built on [catenae](https://github.com/tap/catenae): analyzers
that measure a pitch, and processes that change a pitch or a duration. It is one of catenae's
*companion libraries*, as `tap/catedyn` and `tap/cat-af` are, and like any library built on catenae
it meets catenae's public contracts and uses nothing private to it. Its namespace is `catinuum::`.

This file says what is decided for catinuum, and, apart from that, what its pull requests
chose where catedyn's way did not settle it. catenae's `PLAN.md` holds the decisions this library came
from (its D73 and D75), and the detector's design is `docs/design/yin.md`.

## 1. Decisions

Each is the maintainer's, with its date. There are nine; P4 is not used.

| | Decision |
|---|---|
| P1 | **The library, and its name.** *2026-12-23 and 2026-12-30.* A pitch shifter is a library's, written on catenae's public surface: his choice of 2026-12-23. A pitch detector is that library's too, and the library is `tap/catinuum`, a library for pitch and time, written on catenae as catedyn and cat-af are, its name and its repository of the same day: his choices of 2026-12-30 (catenae's D73 as it now reads). |
| P2 | **The detector is catinuum's.** *2026-12-30, which replaces his choice of 2026-12-23 that it was catenae's.* YIN, the pitch detector designed in catenae as its D75, is built here, by that design, taken as written: `docs/design/yin.md`, its section 1 what he settled (Y1 to Y14, the move its Y13). It is catinuum's first pull request. Of the design's work only the analyzer contract's mend was catenae's, which is done. |
| P3 | **The detector is cleared.** *2026-12-30.* His word that the detector's code may be written, which ends the wait of the design's Y2 (its Y14). |
| P5 | **`main` was seeded.** *2026-12-30.* With `README.md` and `NOTICE.md` alone, commit `3797a05`, pushed by his permission for that one push. |
| P6 | **Built as catedyn is.** *2026-12-30.* His word that catinuum is built the same way as catedyn: section 2's rows, each as catedyn has it by catenae's `docs/design/breakout.md`, and section 3's rules. |
| P7 | **Its requirements are `CTN-`.** *2026-12-30.* Where the design says CAT-YIN-nnn, CTN-YIN-nnn; a test that cites a requirement of catenae's keeps its `CAT-`. |
| P8 | **The ratchet's rows are built as catenae's bench is.** *2026-12-31, the recommendation put to him with the second pull request, which he took.* No flag for contraction, as catenae's and catedyn's rows are built, where the design counted with contraction off. A row's checksum is then its key's own. The design's stop on a result's bits between two keys (its section 15) is read of the battery's build, contraction off, where the detector's bits are pinned and are one value on every leg. |
| P9 | **The carried design takes the battery's five figures.** *2026-12-31, the recommendation put to him, which he took.* `docs/design/yin.md` gains its section 17, the five figures the battery read beside the design's, each with its requirement; the sections before it stay as they were written. |
| P10 | **No fixed point.** *2026-12-31, the recommendation put to him with the counts, which he took. It ends the design's Y7, fixed point after a model.* The detector is `float`'s and `double`'s, and no kernel in fixed point is on the roadmap. A host whose samples are fixed point makes them `float` at the head of the detector's chain, by `convert<S, float, 1>` where `sanitize` stands: nothing after it goes back to the host's audio, the results are those of the float chain over the same samples, bit for bit, and the worst call is the ratchet's `callmax_pitch_q31` beside `callmax_pitch_f32`. The Pitch page shows it. What is given up is a core with no floating-point unit, where the `float` chain is too slow to use: `pitch_f32` on `m4-softfp` in `bench/baselines.json`. |

## 2. As catedyn is built

Each row is as catedyn has it, by catenae's `docs/design/breakout.md` (the E numbers are that
plan's, each the maintainer's choice for catedyn) and catedyn's own `PLAN.md`, and is catinuum's by
P6. What he changes is changed here.

| | As catedyn has it | Here |
|---|---|---|
| O1 | catenae is a checkout at a pin: no submodule and no `FetchContent`, the commit one file, the checkout beside the library or named by a cache variable, an including project's own target used first, configure stopping off the pin unless told not to (E26). | `catenae.pin`; `../catenae` or `CATINUUM_CATENAE_ROOT`; `-DCATINUUM_CHECK_PIN=OFF`; `cmake/catinuum_catenae.cmake`, `scripts/fetch_catenae.sh`. |
| O2 | CMake alone, until waf is asked for (E31). | The same. |
| O3 | Every leg from the first pull request, each at both check levels, and a nightly against catenae's `main`; catenae's CI does not build the library (E30, E31). | `.github/workflows/ci.yml`, section 6. |
| O4 | catenae's rules adopted by name, or the plan says which are not (E31). | Section 3. |
| O5 | Requirements of its own under its own prefix, `CDY-` (E28); a test that cites a requirement of catenae's keeps its `CAT-`. | `CTN-` (P7). |
| O6 | Its names in an inline namespace spelled by catenae's `CATENAE_CHECKS_NAMESPACE`, so an object built at one check level does not link into an image built at the other (E15, catenae's CAT-ABI-003); a trait of catenae's specialised in `namespace catenae` (E2). | `CATINUUM_BEGIN_NAMESPACE` and `CATINUUM_END_NAMESPACE`, `include/catinuum/namespace.h`. |
| O7 | Its own `PLAN.md`, `CLAUDE.md`, `.clang-format`, `.clang-tidy` and workflows (E31). | The same, the two formats' files catenae's copied whole. |
| O8 | A file at its root that catenae's source checks and trace read it by (E16), the checks run from the checkout at the pin. | `workshop.toml`. |
| O9 | Its battery built with the test support catenae offers, public and provisional (E17). | `tests/CMakeLists.txt`. |
| O10 | After its seed, `main` is reached by pull request (E32). | Everything after the seed (P5) by pull request. |
| O11 | No license is chosen: no license file and no identifier, the banner `Copyright 2026 Timothy Place` (E33: as catenae's). | The same, as `NOTICE.md` has said since the seed. |

Six things the first pull request chose that catedyn's way and the design do not settle. They are
not the maintainer's choices, and each stands until he says otherwise:

- **The design's second pull request is split in two.** The design's section 12 has the detector's
  header, requirements, battery, ratchet and probe set in one pull request. Here the ratchet's rows
  and the probe set `yin`, with its ceilings and the design's gate over that set's image
  (`link_gate.YinImageHasNoSoftwareDouble`), follow in a pull request of their own (section 7): they
  need the bench's build, its job and its records, which catedyn too brought after its seed. What
  the detector links is held in the first all the same (CTN-YIN-018): on the Cortex-M legs catenae's
  `scripts/link_gate.py` reads an image of a `float` detector whose design is made at run time
  (`tests/link/yin_made_at_run_time.cpp`), and refuses the same image in `double` where double is
  software.
- **The link cases stand on a fixture.** catedyn's link cases link its compiled designers. catinuum
  compiles no source yet, so `tests/fixtures/catinuum_fixtures/level_word.cpp` is the function the
  cases compile at each level. The library's first compiled source takes its place.
- **No site until the pages.** catedyn's `docs.yml` builds a guide, a reference and the
  requirements' pages by catenae's `scripts/build_site.sh`, which needs a guide and a Doxyfile.
  catinuum had neither, so it had no such workflow until the pages' pull request, and until then
  the checks job of `ci.yml` ran StrictDoc's export over the requirements, alone, so that a
  document StrictDoc would refuse was seen in the pull request that wrote it. The third pull
  request brought the site and `docs.yml` (below), which reads the requirements with StrictDoc on
  every run, and the step left the checks job with it.
- **The nightly's hour** is catedyn's, 13:41 UTC.
- **Three refusals beyond the design's four.** The design's section 3 refuses a format that is not
  `float` or `double`, a window that is not whole hops, a longest period under 3 and a window under
  the longest period. The header refuses three more, each with a message of its own
  (CTN-YIN-001): no channel, which has no result; a `Longest` above 2^17 frames, since from 2^18
  a `float` period does not hold its 32nds of a lag and can be the longest lag plus 1 itself, where
  the detector promises less; and a `Window` above 2^31 frames, which the state's 32-bit counts do
  not hold. Without the last two a type would compile and break a promise. And a pitch of a spec
  that is under the format's smallest normal value is out of range (CTN-YIN-003), where the design
  does not speak of one: its reciprocal can overflow, which GCC refuses in a constant expression. At
  run time a thread that flushes to zero reads such a pitch as 0, a pitch not given.
- **What the battery read beside the design's figures.** The carried design was as catenae
  published it. Where the battery met what the design's programs did not, the requirement says
  that the battery read it; since P9 the design's section 17 lists them too: a wrong pitch 29.2 ms after a change of
  note, where the design's last is 4.6 ms (CTN-YIN-025); the chain's ring by 3 read once at 7.58
  frames, where the design has 5.97 to 6.41 (027); a tone from 0.462 to 0.483 cycles per sample
  with no highest pitch given, read as itself 50 to 66 cents sharp, where the design has a
  fraction of it (035); a sung vowel read high at a threshold of 0.2 with no room, in a third of
  its pitches (020, 021); and the chain's delay by 3 within 1.91 frames, where the design has 1.9
  (015).

Eight things the second pull request, the ratchet's rows and the probe set, chose the same way. They
are not the maintainer's choices either:

- **The chain's low-pass is a table.** The design's counted workload made the low-pass with
  catenae's compiled designer, which works in double: in the probe that would link software double
  where the unit has none. The rows and the probe take one constant by `from_table()`, and
  `tests/test_pitch_tables.cpp` holds it to the designer, citing catenae's CAT-BIQUAD-DESIGN-005 as
  catedyn's test of its rows' table cites its own. It stood in `bench/` while catinuum had no
  example; the third pull request moved it to `examples/pitch_tables.h`, where catedyn keeps the
  tables its rows run.
- **The rows' workloads.** Each is the design's counted workload: 400 calls from rest, the last
  160 counted there. The detector alone is given calls of 12 frames, what the chain's call of 48
  hands it. The tone is the design's table's, a sawtooth of 220 Hz at 12 kHz, given to the
  detector with no chain.
- **Every row stands its last 160 calls between the markers**, where the design names them for
  `callmax_pitch_f32` alone: under QEMU the plugin then gives each row's sum over them, a frame's
  count once the window is full, which is what the design's stop is asked of (its section 15).
- **The rows are built as catenae's bench is** (since decided, P8), with no flag for contraction,
  where the design's count was made with it off: a row's checksum is its key's own, and on a key whose unit fuses a
  multiply and an add a row is fewer instructions than the same workload with contraction off,
  which is the build the design's stop compares.
- **The design's stop on a result's bits between two keys is read of the battery's build** (since
  decided, P8). Its section 15 stops the work where a result's bits differ between two keys. The detector's bits are
  pinned with contraction off, and there the pins are one value on every leg; built that way the
  rows print one checksum on every key. As the bench builds them a row's checksum is its key's
  own: the host and the soft-float M4 print one value, and a key whose unit fuses a multiply and an
  add may print another, the M55 not the M4F's. That is taken as this choice of build and not as the
  stop. Building the rows with contraction off, as the
  battery is built, would make the checksums one and the counts those the design's stop compares.
- **A row checks what it hears.** `ok=1` asks that the row made its 40 results and that they are
  what the row is said to hear (`bench/README.md`): the record holds counts and no checksum, so
  nothing else would stop a row whose detector no longer found its tone.
- **The probe's calls** are `reset`, `design` and `process`. Its chain is an object a design is set
  into, so it is data and no constant; the stack probe measures the call that ends a hop on a
  pitch. Its comment cites CTN-YIN-018 in words and with no marker: the trace reads `tests/`, and
  neither catenae's probes nor catedyn's carry one.
- **The ceilings' libraries are catenae alone** (`workshop.toml`), and the allocator's gate reads
  catenae's archive and the probe's object: catinuum has no archive until it compiles a source.
  The detector's own gates of the first pull request stay in `tests/`, beside the design's. The
  bench holds the gate's proof on its own image too, as catedyn's does: the probe with its low-pass
  made at run time is refused where double is software
  (`link_gate.ALowPassMadeAtRunTimeLinksSoftwareDouble`).

What the third pull request, the pages, chose the same way, part by part. These are that pull
request's choices and not the maintainer's, and each stands until he says otherwise.

The example (`examples/pitch.h`, `pitch.cpp`):

- **The low-pass's table is the example's.** `bench/pitch_tables.h` is `examples/pitch_tables.h`,
  its namespace `example`, as catedyn's rows take their tables from its examples; the rows, the
  probe and `tests/test_pitch_tables.cpp` include it from there. No instruction of a row and no
  figure of the probe moved: built for the M4F from `ded425b`, the commit before the move, and from
  the move, each of `catinuum_icount_*`, `catinuum_probe_yin` and `catinuum_stack_yin` is the same
  under `arm-none-eabi-objdump -d`.
- **The five chains are one variable template**, `example::pitch_by<Factor>`, with
  `pitch_by_t<Factor>` its type, where catedyn's examples name each chain: the design writes the
  chain once, with `Factor`. The meter's tap stands ahead of the detector's, at the detector's hop
  and window, so the two give a result in the same call, of the same frames.
- **A rate takes a factor from a table of the design's nine rates** (`example::factor_at()`), and
  any other rate takes none, 0: the design measured those nine, and says of a rate under 22.05 kHz
  that it wants a type of its own.
- **`example::hertz()` takes the host's rate and the factor**, so a host writes neither the
  detector's rate nor a division by it.
- **The program's host picks by two function pointers**, a reset and a callback, once, when it
  learns its rate: the chain at each factor is a type of its own, so something must choose among
  five at run time, and a host chooses once. Its callback reads the two analyzers' states by
  `chain_t::template stage_state<T>()`: catenae has a function of the namespace for a stage of a
  chain whose type depends on a template parameter, and none for its state.
- **A callback is 48 frames**, whole groups of all five factors, so every buffer is a fixed extent
  and the chain is called with arrays. A callback of 64 frames is no whole number of groups by 3:
  such a host passes spans, and the chain returns the frames it wrote.
- **What it plays** is a tone of 220 Hz in eight partials, each 1/h, then white noise, then
  silence, a fifth of a second each, at 24, 32, 48, 96 and 192 kHz, one rate a factor, and then
  asks for 16 kHz, which has no chain. The tone is partials and no sawtooth drawn frame by frame:
  such a sawtooth aliases at the lower rates, and the reading is then the aliases' as much as the
  detector's. Each partial is a point turned by its angle in float, so no frame calls the maths
  library.
- **What it checks**: over each sound's second half, the tone within 0.1 Hz of 220 and its level
  between -20.5 and -18.5 dBFS, noise and silence with no pitch, and silence at an aperiodicity of
  exactly 1 and no energy; that at least 8 results of each sound were judged, so that a detector
  that gave none does not pass; and that 16 kHz has no chain. `pitch.h` holds by `static_assert`
  what no reading shows: the factor of each of the nine rates, and the lags the example's detector
  searches, 5 to 300. That the chain has its low-pass and its `sanitize` is held by the C ABI's
  battery and `tests/test_pitch_tables.cpp`.
- **`examples/flush_to_zero.h` is catenae's, carried**, as catedyn carried it: the chain's filters
  are recursive, and at the audit level they stop a thread that does not flush subnormals where the
  build says it does.
- **Every leg builds and runs the example** by the default of `CATINUUM_BUILD_EXAMPLES`, as
  catedyn's legs do theirs; `bench.yml` turns it off, as catedyn's does.

The C ABI (`capi/`, `tests/capi/`, `notebooks/catinuum_py.py`):

- **The entries' names.** The chain at each factor is `pitch_by_2`, `pitch_by_3`, `pitch_by_4`,
  `pitch_by_8` and `pitch_by_16`, the example's own name; the chain by 4 with a part left out is
  `pitch_unsanitized` or `pitch_unfiltered`; the detector alone is `detector`.
- **"Without `sanitize` and without the low-pass" is two chains**, each the chain by 4 with one part
  left out and the meter kept, so the notebook shows what each part is for by itself.
- **One row reads one quantity**, by the glossary's word: `period`, in frames of the detector's own
  input, 0 for no pitch; `aperiodicity`; and `level`, the meter's reading in dBFS, minus infinity
  for silence. No row gives hertz: the rate is the host's, and a notebook divides.
- **A fourth row, `results`**, which the design does not name: the detector's count of results since
  the reset, so that a caller whose calls are no whole hop knows which call brought a result.
- **The detector alone is the example's type**, `yin<float, 1, 300, 120, 360>`, in a chain of its
  one tap, which passes its input; it ships as the example's design, and
  `make(lowest, highest, threshold)` takes the spec's three members as doubles, pitches in cycles
  per sample, and returns the designer's status. A number past `float`'s largest is refused, as the
  designer refuses an infinity, and is never cast, which would be undefined; a pitch nearer 0 than
  `float` reaches is one not given, as a 0 is.
- **One more row on the detector alone**, which the design does not name, for the notebook: `lags`,
  the shortest and the longest lag its design searches. No row gives the difference function: only
  the state's member `curve` holds it, which the header says nothing reads after a call, so a
  notebook computes the function from the method's formula and holds the detector's period and
  aperiodicity against it.
- **No requirement of catinuum's own.** catedyn's C ABI has none: the battery cites catenae's
  CAT-CAPI-001 to 007, here over catinuum's manifest.
- **What every chain entry is run over.** Beside a tone and noise, two sines above the detector's
  range, of 4 and 5.2 frames a period of its input, with a frame that is not a number in each: an
  entry without its `sanitize`, or whose detector has another shortest lag, reads one of them
  otherwise. The chain without `sanitize` is given the sines finite.
- **The capacities** are each entry's largest size in whole 64-byte lines, as catenae's are. The
  sizes were read on x86-64 at both check levels and are the same there
  (`catinuum_c_<name>_layout`), and the definitions' assertions held them where the objects were
  compiled, for the four Cortex-M targets and for Hexagon; MSVC and AppleClang were not built. A leg
  whose sizes pass a capacity stops at that assertion, and the row is then raised.
- **`capi` is in `workshop.toml`'s `[public_surface]`**, which catedyn's list leaves out: the
  definitions include catenae's `capi/` headers, which name no `detail`.
- **Every leg builds the C ABI** by the default of `CATINUUM_BUILD_CAPI`, as catedyn's legs do
  theirs, a cross leg its objects alone; `bench.yml` turns it off, as catedyn's does. The notebooks
  job of `ci.yml` builds the shared target alone and runs the notebook over it.
- **`notebooks/catinuum_py.py` comes with the C ABI**, ahead of the notebook: it is how the shared
  target was tried from Python, and the notebook's first cell imports it.
- **The battery's makes of the detector** take 48 to 1500 Hz at 12 kHz and a threshold of 0.15, and
  its signal a tone in noise whose dip lies between that threshold and the example's, so that the
  threshold the numbers gave is heard and not only stored.

The notebook (`notebooks/pitch.ipynb`, `guide/src/figures/pitch/`, and its job in `ci.yml`):

- **Its signals are the battery's where the battery has them**: the steady tones with and without
  the low-pass, the NaN, the three sung lines and the room, and the changes of note, each drawn
  again in Python from the same xorshift at the same seeds, so its counts are those the battery's
  `[ measured ]` lines print. A sine is summed there by the battery's series, and not by a maths
  library's, so that a count that stands at a threshold is the same on another machine. The noises
  are numpy's, at a fixed seed: the battery's take twelve draws a frame, too many for Python, and
  its counts are not repeated here.
- **The window is a vowel held at 244 Hz.** Its third partial stands by the first resonance, so d'
  has a dip at a third of the period that the default threshold passes over and a threshold of 0.2
  would take: the same thing that reads a sung vowel high in a room.
- **The notebook reads between lags by the paper's formula**, and holds the detector's period to
  where that read is least, within 0.01 frames, and its aperiodicity to the curve's, within 1e-6.
  The bound on the period is CTN-YIN-042's.
- **A threshold of 0.2 is heard through `detector`**, given what the chain by 4 left: no entry
  makes a chain's detector. A design for 80 to 1000 Hz is heard the same way, over sines below its
  range, in it and above it: one above can be read as a fraction of itself, which the page
  warns of where it shows how a range is narrowed.
- **The delay of a chain is measured**, from the phase of a tone at 50 Hz, since no row gives
  `latency_before<T>()`; the instant a result describes is worked from it.
- **"Right for good" is the first result after which every one is within 5 cents of the new note**,
  the design's words for a new note, over the 60 to 80 ms a sound goes on after its change.
- **Five figures**: one window's d and d', the low-pass, the room, a change of note and the
  aperiodicity. The cost is a table read from `bench/`'s records, and no figure.
- **The costs over the whole run are said to be that**: `pitch_f32` is counted from rest, with
  start-up and the workload's own noise in it, so its count over its frames is a little over a
  frame of the chain. The design's figure for a frame is higher because its build has contraction
  off (`bench/README.md`). Neither that chain nor the probe's has the level meter, and the notebook
  and the page say so.

The site (`guide/`, `docs/Doxyfile`, `docs/reference.md`, `docs/glossary.md`,
`.github/workflows/docs.yml`):

- **The site's path is `/catinuum/`** (`guide/book.toml`'s `site-url`), formed as catedyn's
  `/catedyn/` and catenae's `/catenae/` are: the path the project's pages would be served from. It
  is not published: `docs.yml` keeps it as the run's artifact, as catedyn's does. A page links to
  catenae's guide and reference where they are published, `https://tap.github.io/catenae/`.
- **The theme is catenae's at the pin**, `guide/theme/santafe.css` and `santafe.js` copied whole,
  the same bytes catedyn carries.
- **The book is About this guide, Pitch and the Glossary.** The About page says what catinuum is,
  which of catenae's pages a reader is taken to know (Meters and the analyzer contract first), and
  that the guide starts at Pitch. Its sentence on the three steps of a page is catedyn's About
  page's, from catenae's rule for a chapter (catenae's `PLAN.md` section 11.3). The design's place
  for the page, after Loudness and true peak (its section 11.2), is a place in catenae's guide and
  went with the detector's move (P2); here Pitch opens catinuum's own book.
- **The glossary's three rows stand in one table, Pitch**, each written from the design's sections
  3 to 5, the header's card and the requirements' words (CTN-YIN-004 to 008). *Dip* and *depth* are
  said inside the rows of *lag* and *aperiodicity* and have no row of their own: the design names
  three. The row of *period* tells it apart from the type's `Longest`; the row of *aperiodicity*
  says that it is no level and that a low one does not vouch for the period.
- **No register of assumptions.** catedyn's `docs/assumptions.md` holds the row its stages carried
  from catenae. catinuum has stated none: what the detector assumes of its input is in its card,
  with the chain that makes it so, and has no `AOU-` number. So there is no such page, the Doxyfile
  reads none, and the reference's main page points to catenae's register.
- **No print edition.** catedyn has none; catenae's script builds one only where a tree has
  `guide/print/build.sh`.
- **The requirements' pages list the results of both images**, `catinuum_tests_yin` and
  `catinuum_capi_tests`: the target `catinuum_test_images` builds them and
  `catinuum_test_images.txt` lists them, as catedyn's root `CMakeLists.txt` does its own, by the
  property catenae's `catenae_add_test_image` keeps. The docs job builds them with the examples'
  programs off and the C ABI on, as catedyn's does, so the shared target is built there too.
- **`guide/src` is `workshop.toml`'s guide**, as catedyn's is: `check_detail.py` then reads the
  fenced code of the pages, and `check_budgets.py`, which reads `guide/src` of any tree, holds each
  page to catenae's 1,700 words.
- **catenae's requirements come from the checkout `workshop.toml` names**, `../catenae`:
  `scripts/build_site.sh` reads that table and takes no other checkout, so a site built by hand
  wants catenae at the pin beside the tree, as `scripts/fetch_catenae.sh` puts it and `docs.yml`
  has it.

The chapter (`guide/src/pitch.md`, and the two parts of `examples/pitch.cpp` it brought):

- **What one would naturally write is compiled in the example**, as catedyn's Dynamics page
  includes its two mono compressors from `dynamics.cpp`: `naive_period()`, the lag from 23 to 1200
  frames at which a window of 1440 frames at 48 kHz differs least from itself, by the sum of
  squares. The program gives it its own tone of 220 Hz, prints the lag it takes, 1091 frames, five
  periods, and the terms it summed, which the function counts, and asks that the lag is that one:
  the tone's period is 218.18 frames and five of them lie nearer a whole lag than one does, by a
  factor of four in the difference, so the reading is the same on every leg that was run. No
  instruction count of it is given, since none was measured on a target.
- **A design set between calls is in the example too**, since the page shows it as compiled code:
  `for_a_voice()`, a design for 80 to 1000 Hz made in `float` where the host learns its rate and
  set by `apply_design<detector_t>()` into the host's own copy of the chain by 4. The program asks
  that the design searches lags 12 to 150, that at least 8 results came after it and that each is
  still the tone's.
- **The page's sections.** The three steps, the third in seven parts (the first dip, the chain, the
  chain for a rate, a result every hop, the instant a result is of, a new design, a callback's
  cost), then "What it does not do" and the reference, where catenae's pages have "What was given
  up". It shows four of the notebook's five figures; the aperiodicity's is in the notebook alone,
  its two medians quoted.
- **Where each number is from.** The naive reading and the lines of output are the example's on
  x86-64 Linux with GCC 13; the instant's three ages, the sung saw in a room of 1.00 s, the range's
  two ends, 3, 4 and 5 kHz read as fractions and the tone over noise are the requirements'
  (CTN-YIN-015, 020, 029, 034, 036); the cost is `bench/baselines.json`'s `callmax_pitch_f32` and
  `bench/ceilings.json`'s `sizeof.state`, `sizeof.workspace` and `stack.process.measured`; every
  other number is the notebook's. Where the design's prose has another figure for the same thing,
  the page has the notebook's, which is the battery's.
- **The cost is the call that ends a hop**, and no count of a frame: the row counted whole holds
  start-up and the calls that fill the window, and a frame's count with the window full is the
  design's, in no record.
- **Two notes at once** is said to be not measured, as the design's section 16 says of two notes
  held together, and the reader is sent to the change of note, the one case of a window that holds
  two.

What the pull request after the pages chose the same way. The maintainer asked on 2026-12-31 for a
limit on tones above a narrowed range, in the requirements and on the card; the words and the
measurement are the pull request's:

- **CTN-YIN-045 is a limit of its own**, beside CTN-YIN-034, which speaks of a `highest` of 0.175
  and of tones over 0.221 cycles per sample. It says what a range does to a tone above it: a clean
  sine of 4.53 frames or more is read at the first whole number of its periods that the range
  reaches, and has no pitch where it reaches none; a shorter or a brighter tone less regularly so.
- **It is measured on three ranges**, 80 to 1000, 200 to 400 and 100 to 120 Hz at 12 kHz, in
  `float`, with a sine, a saw and a pulse, and behind the chain at four tones; and a pulse below a
  fourth, 40 to 1000 Hz, which can be given a pitch.
- **The card gives both**: above the design's range, and above 0.221 cycles per sample whatever the
  range; and that it is a sine or a saw below the range that has none, where it said a tone; and
  `yin_spec` says that its bounds reject no tone. The Pitch page says a sine of both in the same way.

What the pull request that drops fixed point (P10) chose the same way:

- **The chain for a fixed-point host is a template of its own**, `example::fixed_pitch_by<S, Factor>`
  for q15, q31 and Q4.27, beside `pitch_by<Factor>`: the same chain with `convert<S, float, 1>` for
  its first stage. `examples/pitch.cpp` runs it in q31 by 4, and `tests/test_pitch_example.cpp` holds
  its output and its results to the float chain's, bit for bit, in the battery's build: in q31 by
  each factor, and in q15 and Q4.27 by 4.
- **The row `callmax_pitch_q31`** is `callmax_pitch_f32`'s call over the same noise in q31. It is the
  page's number for what the conversion costs. The C ABI has no q31 row.
- **The carried design takes a section 18**, which says that its fixed point is dropped and where;
  the sections before it stay as they were written, as P9 has them.

## 3. The rules, as catedyn adopts them

By P6 and row O4. catenae's decisions by name, as catenae's `PLAN.md` words them, with
catinuum's names where they name catenae's:

- D2: strict C++17, one code path, clean at 17, 20 and 23.
- D21 and D22: no exceptions, no RTTI, no heap; what can fail returns a `status` or an `expected`,
  outside the audio path.
- D34, D50 and D54: a stage is a configuration; its state and its workspace are plain aggregates.
  D49: the configuration resets the state. D11: an analyzer reads a signal and changes nothing.
- D6, D13, D29 and D42: channel counts, formats, ratios and layouts are compile-time; a chain is a
  type. D35 and D10: a stage publishes how its output arrives.
- D27: run-time checks where a caller's buffers enter, the library's promises at the audit level.
- D24 and D36: a stage or an analyzer is `<name><S, ...>`, the sample type first and always
  written.
- D4: templates whose numbers matter are headers, the rest one static library.
- D40: include guards, `CATINUUM_<PATH>_<FILE>_H`. D20 and D30: naming and formatting, by catenae's
  `.clang-format` and `.clang-tidy`.
- D31: warnings are errors under catenae's sets. D23: MISRA C++:2023 and ASIL B in mind, nothing
  claimed.
- D12: published literature only, cited; honest limits stated and pinned by a test.
- D32: a header's requirements are a StrictDoc document, each limit a requirement a test pins.
- D53: a guide chapter is written by a spawned agent on the Fable model.
- `STYLE.md` and the glossary's words; a header comment's budget of 72 lines; one home per fact; a
  measured number quoted with the command that reproduces it, and never typed in.

Not adopted: D26, the amalgamation (catinuum ships none), and waf (O2). D28, the FFT back ends, is
not met yet: the detector has no transform.

## 4. What is here

`include/catinuum/` is the library: `yin.h`, the detector, with its kernel `detail/yin_kernel.h`,
and `namespace.h`; `catinuum/catinuum.h` includes every public header. It is headers alone, the
detector's designer being a constant expression, so the target `catinuum` is an interface library
until a source is compiled. `requirements/` holds the StrictDoc documents (`yin.sdoc`, CTN-YIN-).
`tests/` is the battery, in two images: the C ABI's, `catinuum_capi_tests`, under `tests/capi/`
(below), and the detector's, `catinuum_tests_yin` (`test_yin.cpp`, the promises, over
`yin_support.h` and its pins in `support/yin_fingerprints.h`; `test_yin_accuracy.cpp`; and the
limits, `test_yin_limits.cpp`, `test_yin_limits_notes.cpp` and `test_yin_limits_rooms.cpp`), the
compile-fail cases (`tests/compile_fail/yin_*.cpp`), the link cases (`tests/link/`, over the fixture
of `tests/fixtures/`) and, on the Cortex-M legs, the link gate over a `float` detector's image.
`examples/` is what the pages include: `pitch.h`, the chain ahead of the detector at its five
factors, with a level meter beside the detector, the factor a rate takes and a period as hertz;
`pitch.cpp`, a host that picks the chain for its rate and prints what it reads, with what one would
write first, the lag of a window's least difference, read beside it, and a design made at run time
and set between calls, which CTest runs on every leg (`example.pitch`); `pitch_tables.h`, the chain's low-pass as a table, which
`tests/test_pitch_tables.cpp` checks; and `flush_to_zero.h`, what a host does once on its audio
thread. `capi/` is the C ABI, catenae's machinery over catinuum's manifest under the prefix
`catinuum_c_`: `catinuum_manifest.h`, one section, `pitch`, of eight entries (the example's chain at
each factor, the chain by 4 without `sanitize` and without its low-pass, and the detector alone,
made from a spec's numbers), each with rows that read what its analyzers hold; `catinuum_c.h`, the C
header; `pitch.cpp`, the section's definitions; and `exports.txt`, the 78 functions the shared
target `catinuum_c` exports and nothing else. Its battery is `tests/capi/` (`test_capi.cpp`, each
entry against its chain bit for bit, and `consumer.c`, a C11 caller), and `notebooks/catinuum_py.py`
loads the shared target through catenae's bridge for the executed notebook, `notebooks/pitch.ipynb`,
the Pitch page's measurement record, which draws its five figures (`guide/src/figures/pitch/`).
`bench/` is the harness, built with `-DCATINUUM_BUILD_BENCH=ON`: the ratchet's five rows
(`icount/yin_main.cpp`), the probe set `yin` (`probe/yin_probe.cpp`), both over that table, their
records (`baselines.json`, `ceilings.json`) and `README.md`, which says what each row runs and names
the Bench run a record was copied from. `guide/` is the guide, an mdBook as catenae's is:
`book.toml`, the theme, and under `src/` the About page, the chapter Pitch (`pitch.md`, its
listings `examples/pitch.h`'s and `pitch.cpp`'s, its numbers the notebook's, the bench's records'
and the requirements') and the Glossary, which prints the rows of `docs/glossary.md`
(*lag*, *period*, *aperiodicity*). `docs/Doxyfile` is the reference's, over `include/`,
`docs/reference.md`, its main page, and the glossary. The site is the three together, the guide at
its root, the reference under `api/` and the requirements under `requirements/`, built by catenae's
`scripts/build_site.sh` over this tree (section 5); the target `catinuum_test_images` builds the
battery's images whose results the requirements' pages list. `docs/design/yin.md` is the detector's
design, with the record of its two readings (`docs/audits/2026-12-26-yin-design.md`), each carried from
catenae; `NOTICE.md` names the commits. Its sketch went with the detector's last pull request:
`bd4b6f5` is the last commit on `main` that holds `docs/sketches/yin/`, and the numbers that the
design and the requirements quote from it are printed again there.

## 5. Build and test

```sh
scripts/fetch_catenae.sh                       # catenae at the pin, into ../catenae
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release # -DCATENAE_CHECKS=audit, -DCATENAE_CXX_STANDARD=20
cmake --build build                            # -DCATINUUM_CATENAE_ROOT=DIR for another checkout
ctest --test-dir build --output-on-failure     # -L compile_fail, -L link; -L link_gate on Arm
```

The examples' programs are built with the battery and run by CTest (`ctest -R '^example\.'`);
`-DCATINUUM_BUILD_EXAMPLES=OFF` leaves them out. The C ABI is built with them, its objects on every
target and on a host the shared target `catinuum_c`, whose battery, C11 consumer and, on Linux,
exports' pin CTest runs (`ctest -L capi`); `-DCATINUUM_BUILD_CAPI=OFF` leaves it out. The bench is
`-DCATINUUM_BUILD_BENCH=ON`, at `boundary` alone; `bench/README.md` has the commands that count its
rows and measure its probes with catenae's `scripts/icount.py` and `scripts/ceilings.py`.

The notebook is executed by catenae's script over this tree, in the environment catenae's
`notebooks/requirements.txt` pins, with Ubuntu's `fonts-inter`; `check` executes it again and
compares what it prints and draws with what is committed, and `execute` writes it and its figures:

```sh
python3 ../catenae/scripts/notebooks.py --root . check
python3 ../catenae/scripts/notebooks.py --root . execute pitch
```

The site is built by catenae's script over this tree, into `build-docs/site`, with mdBook 0.4.40,
Doxygen and StrictDoc at catenae's pin on `PATH`, every warning an error and every link inside it
checked; with `CATENAE_TESTS` naming the battery's images, each requirement's page lists the results
of the tests that cite it:

```sh
cmake --build build --target catinuum_test_images
CATENAE_TESTS="$(cat build/catinuum_test_images.txt)" ../catenae/scripts/build_site.sh .
```

catenae's source checks read this tree's `workshop.toml` when given `--root .`: `check_guards.py`,
`check_layout.py`, `check_umbrella.py`, `check_detail.py` (the code, and the fenced code of the
guide's pages), `check_budgets.py` (a header's comments, the README and each page of the guide),
`check_requirements.py` (the trace, with catenae's `CAT-` read from `../catenae`), and with a Clang
compile database `check_naming.py` and `check_shifts.py`. The cross legs take catenae's toolchain
files: `-DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake` and the others, as
catenae's `CLAUDE.md` says.

## 6. The legs

Linux GCC 13 and Clang 18, Windows MSVC, macOS AppleClang, ASan with UBSan, the Cortex-M4 with soft
float, the M4F, the M33 and the M55 under `qemu-system-arm`, and Hexagon under `qemu-hexagon`, each
at C++17 and both check levels, against catenae at the pin (`.github/workflows/ci.yml`), the
examples' programs built and run with the battery on each, and the C ABI built on each: its shared
target and its battery on the hosted legs and the sanitizers', its objects on the cross legs. A job
runs the source checks, the trace, clang-format and clang-tidy, and another executes the notebook
again against the shared target and compares. The nightly builds Linux GCC 13 and Clang 18 at both
levels against catenae's `main`.

`.github/workflows/docs.yml` is catedyn's with catinuum's names: on every pull request and push
to `main` it builds the battery's images with GCC 13 and then the site, by catenae's
`scripts/build_site.sh` at the pin, with mdBook and StrictDoc at catenae's pins, and keeps the site
as the run's artifact, `catinuum-site`; it is not published. Its gate, `Docs gate`, passes when the
site was built.

`.github/workflows/bench.yml` is catedyn's with catinuum's names: on catenae's six keys it counts
the rows against `bench/baselines.json`, and on the five QEMU keys measures the probes against
`bench/ceilings.json` and, on the Arm ones, runs the link gate over them.

## 7. The roadmap

The detector's parts are items 2 and 3 of the design's section 12; its item 1, the analyzer
contract's mend, was catenae's and is done. Item 2 is split in two here, rows 1 and 2, which is the
first pull request's choice (section 2):

| | What | State |
|---|---|---|
| 1 | **The detector in `float` and `double`**: the header and its kernel, the requirements, the battery, on the build this file describes, with the link gate over the detector's own image (CTN-YIN-018). Without the ratchet and the probe set. | Done: pull request 1. |
| 2 | **The ratchet's rows and the probe set**: the detector's counted workloads, and the probe set `yin`, the chain by 4 with a design made at run time, with its ceilings and `link_gate.YinImageHasNoSoftwareDouble` over it (the design's section 11.2). | Done: pull request 2. Its baselines and ceilings are its own Bench run's, 52885209560. |
| 3 | **The pages**: the example, the C ABI's section, the notebook, the guide's page and the glossary's rows (*lag*, *period*, *aperiodicity*), with the site. | Done: pull request 4 (pull request 3 is the wording of a companion library). The example is written: `examples/pitch.h` and `pitch.cpp`, with the low-pass's table moved beside them, built and run on every leg. The C ABI's section is written: `capi/pitch.cpp` over `capi/catinuum_manifest.h`, the shared target `catinuum_c`, its battery (`tests/capi/`) and the bridge's `notebooks/catinuum_py.py`. The notebook is written: `notebooks/pitch.ipynb`, its five figures and its job in `ci.yml`. The site's scaffold is written: the guide's book with its About page and its Glossary, the glossary's three rows (`docs/glossary.md`), the reference's `docs/Doxyfile` and main page, and `.github/workflows/docs.yml`, which builds the site. The chapter is written: `guide/src/pitch.md`, Pitch, with two parts of `examples/pitch.cpp` it includes, the first thing one would write and a design set between calls. |
| 4 | **Fixed point.** | Dropped (P10). A fixed-point host's chain is an example and a section of the Pitch page instead: pull request 6. With it the detector is done, and its sketch is removed (the design's section 12). |

After the detector: **pitch shifting and time stretching**. TD-PSOLA and a phase vocoder are named
(catenae's D73) and neither is designed: each gets a design and a decision of its own here.
catenae's `PLAN.md` section 13 says what a reading found such a library to meet.
