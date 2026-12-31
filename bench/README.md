# catinuum's rows

The ratchet's workloads, one binary per scenario, `catinuum_icount_<scenario>`, built with
`-DCATINUUM_BUILD_BENCH=ON` at `boundary` and counted by catenae's `scripts/icount.py` on catenae's
six keys (`.github/workflows/bench.yml`), each gated against `bench/baselines.json` within
`icount.py`'s tolerance, as catenae's ratchet gates its own and catedyn's gates catedyn's.

**The pitch detector** (`icount/yin_main.cpp`), the four rows of the design's section 11.2
(`docs/design/yin.md`). The detector is the usual one, `yin<float, 1, 300, 120, 360>`, its design a
constant with a highest pitch of 0.175 cycles per sample; the chain by 4 is the one a host at 48 kHz
puts ahead of it. Each row is 400 calls from rest, 4,800 frames of the detector's and 40 results:

| Row | What it runs |
|---|---|
| `yin_f32` | the detector alone, `analyze()` in calls of 12 frames of white noise: every lag is searched and none taken |
| `yin_tone_f32` | the same over a sawtooth of 11/600 of a cycle a frame, 220 Hz at 12 kHz, which it reads as a pitch |
| `pitch_f32` | the chain by 4, `sanitize<float, 1> \| iir_down_by<float, 1, 4, economy> \| butterworth<float, 1, 2> \| tap{detector}`, in calls of 48 frames of white noise at the full rate, 19,200 frames |
| `callmax_pitch_f32` | the same chain over noise that comes again every 1,196 frames, 299 of the detector's, which it reads as a period of 299 frames after many dips: the worst single call of the last 160 (QEMU keys only) |

The noise is the generator of the design's counted workload (`docs/sketches/yin/yin_main.cpp`). The
chain's low-pass is a constant, `bench/pitch_tables.h`, which `tests/test_pitch_tables.cpp` checks
against catenae's designer: that designer works in double, and the probe below must not link it.
Each result's period and aperiodicity go through an FNV-1a-64 fold, the row's checksum, and a row
that does not make its 40 results prints `ok=0`.

The first 240 calls fill the window and its lags; each of the last 160 stands between
`tools/probe/call_marker.h`'s markers, in every row. `callmax_pitch_f32`'s count is the worst of
them, the call that ends a hop and holds the search. The other rows are counted whole, as the
ratchet counts, so under QEMU each holds start-up and the 240 calls that fill. The design's section
10 counts a frame once the window is full, and its section 15 stops the work at a row more than 5 %
above that count. To read a frame of a row, run it under QEMU with the counting plugin: its
`CATENAE_CALL_MAX` line gives the sum over the 160 calls, and that over 160 times a call's frames
(48 for the chain, 12 for the detector alone) is the frame's count:

```sh
qemu-system-arm -M mps2-an386 -nographic -semihosting -d plugin -plugin libinsncount.so \
    -kernel build-bench/bench/icount/catinuum_icount_pitch_f32
```

The rows are built as catenae's are, with no flag for contraction, where the design's count was
made with it off (`docs/sketches/yin/count.sh`). A compiler then fuses a multiply and an add
wherever the unit has the instruction, so a row is fewer instructions on such a key than the same
workload built with `-ffp-contract=off`, the build the design's stop compares, and its checksum is
that key's own: the detector's bits are pinned with contraction off, by the battery.

A baseline is never typed in: it is copied from the `measured-<key>.json` artifacts of the Bench
run that measured it, and the run is named here. The four rows' baselines are to be copied from the
first Bench run; until then `bench/baselines.json` holds none, and the gate stops at each row. To
count them on the host (valgrind on `PATH`), or on a QEMU key with `--key` and `--plugin`:

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DCATINUUM_BUILD_TESTS=OFF -DCATINUUM_BUILD_BENCH=ON
cmake --build build-bench
python3 ../catenae/scripts/icount.py --key host --build-dir build-bench/bench/icount --prefix catinuum_icount_ \
      --baselines bench/baselines.json
```

## The probes and their ceilings

The size and stack probes (`bench/probe/`), `catinuum_probe_<set>` and `catinuum_stack_<set>`, are
built MinSizeRel on the five QEMU keys and measured by catenae's `scripts/ceilings.py measure
--root .` against `bench/ceilings.json`, as catenae's own are: each image's sections, its start-up,
each call's stack (its static worst path and its painted high-water) and the code it reaches, every
figure gated one-sided against its ceiling, the figure as recorded plus 3 %. The sets and their
calls are `workshop.toml`'s `[ceilings.probes]`:

| Set | What it runs |
|---|---|
| `yin` | the chain by 4 ahead of the usual detector, in float, its low-pass `pitch_tables.h`'s table (`probe/yin_probe.cpp`) |

Its calls are `reset`, the chain's reset; `design`, the detector's design made from a spec whose
highest pitch comes through a volatile and set into the chain, so the designer runs in the image;
and `process`, one call of 48 frames. The stack probe measures the call that ends a hop over a
sawtooth whose window is full, the one that searches the lags, takes a dip and reads its period.
catinuum compiles no source yet, so a probe's `core` figures are what it keeps of catenae's archive.

On the four Arm keys catenae's `scripts/link_gate.py` reads the probe too (CTest, `-L link_gate`):
`link_gate.YinImageHasNoSoftwareDouble`, the design's gate, finds no routine of software double and
no double function of the maths library in the chain's image, and
`link_gate.LibrariesAndProbesReferenceNoAllocator` no allocator in catenae's archive or the probe's
object. On the M55, whose unit has double precision, a double's arithmetic is an instruction and no
routine, which the first cannot see. A ceiling is never typed in: it is copied from the
`ceilings-measured-<key>.json` artifacts of the Bench run that measured it, and the run is named
here. The set's ceilings are to be copied from the first Bench run; until then the record holds
none, the table below is empty, and the gate stops at each figure. To measure on a key
(`arm-none-eabi-gcc` and `qemu-system-arm` on `PATH`):

```sh
cmake -S . -B build-size -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake \
      -DCATENAE_M4_FPU=ON -DCATINUUM_BUILD_TESTS=OFF -DCATINUUM_BUILD_BENCH=ON
cmake --build build-size
python3 ../catenae/scripts/ceilings.py measure --root . --key m4f --build-dir build-size
ctest --test-dir build-size -L link_gate
```

<!-- ceilings:begin (scripts/ceilings.py docs; do not edit by hand) -->

<!-- ceilings:end -->
