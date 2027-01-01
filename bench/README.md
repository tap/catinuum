# catinuum's rows

The ratchet's workloads, one binary per scenario, `catinuum_icount_<scenario>`, built with
`-DCATINUUM_BUILD_BENCH=ON` at `boundary` and counted by catenae's `scripts/icount.py` on catenae's
six keys (`.github/workflows/bench.yml`), each gated against `bench/baselines.json` within
`icount.py`'s tolerance, as catenae's ratchet gates its own and catedyn's gates catedyn's.

**The pitch detector** (`icount/yin_main.cpp`), five rows, four of them the design's section 11.2
(`docs/design/yin.md`). The detector is the usual one, `yin<float, 1, 300, 120, 360>`, its design a
constant with a highest pitch of 0.175 cycles per sample; the chain by 4 is the one a host at 48 kHz
puts ahead of it. The fifth came when fixed point was dropped
(`PLAN.md`, P10). Each row is 400 calls from rest, 4,800 frames of the detector's and 40 results:

| Row | What it runs |
|---|---|
| `yin_f32` | the detector alone, `analyze()` in calls of 12 frames of white noise: every lag is searched and none taken |
| `yin_tone_f32` | the same over a sawtooth of 11/600 of a cycle a frame, 220 Hz at 12 kHz, which it reads as a pitch |
| `pitch_f32` | the chain by 4, `sanitize<float, 1> \| iir_down_by<float, 1, 4, economy> \| butterworth<float, 1, 2> \| tap{detector}`, in calls of 48 frames of white noise at the full rate, 19,200 frames |
| `callmax_pitch_f32` | the same chain over noise that comes again every 1,196 frames, 299 of the detector's, which it reads as a period of 299 frames after many dips: the worst single call of the last 160 (QEMU keys only) |
| `callmax_pitch_q31` | that worst call for a host whose samples are q31: the same noise in q31, exactly, through the chain with `convert<q31, float, 1>` at its head where `sanitize<float, 1>` stands (QEMU keys only). Its results are the row above's, bit for bit, so the two checksums are one on each key |

The noise is the generator of the design's counted workload (`docs/sketches/yin/yin_main.cpp`, which
`bd4b6f5` is the last commit on `main` to hold). The
chain's low-pass is a constant, `examples/pitch_tables.h`, the example's chains' too, which
`tests/test_pitch_tables.cpp` checks against catenae's designer: that designer works in double, and
the probe below must not link it.
Each result's period and aperiodicity go through an FNV-1a-64 fold, the row's checksum. A row
prints `ok=1` only when it made its 40 results and heard what the table says: in noise no result a
pitch and each at an aperiodicity under 1, which silence reads as exactly 1; on the tone each of the last sixteen results within 0.2 of 54.5 frames; in the noise that
comes again each of those within 0.05 of 299 frames. The record holds counts and no checksum, so
this is what stops a row that no longer hears its signal.

The first 240 calls fill the window and its lags; each of the last 160 stands between
`tools/probe/call_marker.h`'s markers, in every row. `callmax_pitch_f32`'s count is the worst of
them, the call that ends a hop and holds the search. The other rows are counted whole, as the
ratchet counts, so under QEMU each holds start-up and the 240 calls that fill. The design's section
10 counts a frame once the window is full, and its section 15 stops the work at a row more than 5 %
above that count. To read a frame of a row, build it for a QEMU key and run it with the counting
plugin, catenae's `tools/qemu_insn_plugin/insn_count.c` built as `.github/workflows/bench.yml`
builds it (here at `/tmp/libinsncount.so`): its `CATENAE_CALL_MAX` line gives the sum over the 160
calls, and that over 160 times a call's frames (48 for the chain, 12 for the detector alone) is
the frame's count:

```sh
cmake -S . -B build-m4f -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake \
      -DCATENAE_M4_FPU=ON -DCATINUUM_BUILD_TESTS=OFF -DCATINUUM_BUILD_EXAMPLES=OFF -DCATINUUM_BUILD_CAPI=OFF \
      -DCATINUUM_BUILD_BENCH=ON
cmake --build build-m4f
qemu-system-arm -M mps2-an386 -nographic -semihosting -d plugin -plugin /tmp/libinsncount.so \
    -kernel build-m4f/bench/icount/catinuum_icount_pitch_f32
```

The rows are built as catenae's are, with no flag for contraction, where the design's count was
made with it off (the same sketch's `count.sh`). A compiler then fuses a multiply and an add
wherever the unit has the instruction, so a row is fewer instructions on such a key than the same
workload built with `-ffp-contract=off`, the build the design's stop compares, and its checksum is
that key's own. The design's section 15 also stops the work where a result's bits differ between
two keys. That is read here of the build the detector's bits are pinned in, the battery's, with
contraction off, where the pins are one value on every leg; built that way these rows print one
checksum on every key too. A row's checksum differing by key as the bench builds it is therefore
this tree's choice of build and not that stop (`PLAN.md`, section 2).

A baseline is never typed in: it is copied from the `measured-<key>.json` artifacts of the Bench
run that measured it, and the run is named here. The first four rows' baselines are Bench run
[52885209560](https://github.com/tap/catinuum/actions/runs/52885209560)'s, on every key, and
`callmax_pitch_q31`'s Bench run
[53058206209](https://github.com/tap/catinuum/actions/runs/53058206209)'s, on the five QEMU keys. To
count them on the host (valgrind on `PATH`), or on a QEMU key with `--key` and `--plugin`:

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DCATINUUM_BUILD_TESTS=OFF -DCATINUUM_BUILD_EXAMPLES=OFF \
      -DCATINUUM_BUILD_CAPI=OFF -DCATINUUM_BUILD_BENCH=ON
cmake --build build-bench
python3 ../catenae/scripts/icount.py --key host --build-dir build-bench/bench/icount --prefix catinuum_icount_ \
      --baselines bench/baselines.json
```

## The probes and their ceilings

The size and stack probes (`bench/probe/`), `catinuum_probe_<set>` and `catinuum_stack_<set>`, are
built MinSizeRel on the five QEMU keys and measured by catenae's `scripts/ceilings.py measure
--root .` against `bench/ceilings.json`, as catenae's own are: each image's sections, its start-up,
each call's stack (its static worst path and its painted high-water) and the code it reaches, every
figure gated one-sided against its ceiling: the figure as recorded plus 3 %, rounded up to 64 bytes
for a size and to 8 for a stack, a figure of 0 and the start-up's count of functions their own
ceiling. The sets and their calls are `workshop.toml`'s `[ceilings.probes]`:

| Set | What it runs |
|---|---|
| `yin` | the chain by 4 ahead of the usual detector, in float, its low-pass `examples/pitch_tables.h`'s table (`probe/yin_probe.cpp`) |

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
routine, which the first cannot see. Where double is software the gate's proof runs beside them,
`link_gate.ALowPassMadeAtRunTimeLinksSoftwareDouble`: the probe built again with its low-pass made
where it runs, by catenae's designer, is refused, which is why the rows and the probe take the
table. The probes link catenae's handler, since `design` reads an `expected`'s value; the two
builds the Bench job measures prove the check away and keep none of it. A ceiling is never typed in: it is copied from the
`ceilings-measured-<key>.json` artifacts of the Bench run that measured it, and the run is named
here. The set's ceilings are Bench run
[52885209560](https://github.com/tap/catinuum/actions/runs/52885209560)'s, on the five keys. To
measure on a key (`arm-none-eabi-gcc` and `qemu-system-arm` on `PATH`):

```sh
cmake -S . -B build-size -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake \
      -DCATENAE_M4_FPU=ON -DCATINUUM_BUILD_TESTS=OFF -DCATINUUM_BUILD_EXAMPLES=OFF -DCATINUUM_BUILD_CAPI=OFF \
      -DCATINUUM_BUILD_BENCH=ON
cmake --build build-size
python3 ../catenae/scripts/ceilings.py measure --root . --key m4f --build-dir build-size
ctest --test-dir build-size -L link_gate
```

<!-- ceilings:begin (scripts/ceilings.py docs; do not edit by hand) -->
Probe `yin`: each cell is the recorded figure / its ceiling, in bytes (start-up functions: a count).

| figure | `m4-softfp` | `m4f` | `m33` | `m55` | `hexagon` |
|---|--:|--:|--:|--:|--:|
| `image.bss` | 10,484 / 10,816 | 10,484 / 10,816 | 10,484 / 10,816 | 10,484 / 10,816 | 9,756 / 10,112 |
| `image.data` | 1,436 / 1,536 | 1,436 / 1,536 | 1,436 / 1,536 | 1,436 / 1,536 | 72 / 128 |
| `image.rodata` | 2,160 / 2,240 | 2,160 / 2,240 | 2,160 / 2,240 | 2,160 / 2,240 | 2,059 / 2,176 |
| `image.text` | 11,672 / 12,032 | 9,944 / 10,304 | 9,764 / 10,112 | 9,828 / 10,176 | 11,692 / 12,096 |
| `core.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.text` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.bss` | 9,468 / 9,792 | 9,468 / 9,792 | 9,468 / 9,792 | 9,468 / 9,792 | 9,468 / 9,792 |
| `unit.data` | 68 / 128 | 68 / 128 | 68 / 128 | 68 / 128 | 68 / 128 |
| `unit.rodata` | 2,072 / 2,176 | 2,072 / 2,176 | 2,072 / 2,176 | 2,072 / 2,176 | 2,048 / 2,112 |
| `unit.text` | 2,478 / 2,560 | 2,266 / 2,368 | 2,262 / 2,368 | 2,324 / 2,432 | 3,664 / 3,776 |
| `sizeof.state` | 8,820 / 9,088 | 8,820 / 9,088 | 8,820 / 9,088 | 8,820 / 9,088 |  |
| `sizeof.workspace` | 648 / 704 | 648 / 704 | 648 / 704 | 648 / 704 |  |
| `startup.functions` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `startup.stack` | 12 / 16 | 12 / 16 | 12 / 16 | 12 / 16 |  |
| `stack.design.measured` | 56 / 64 | 24 / 32 | 24 / 32 | 24 / 32 |  |
| `stack.design.static` | 56 / 64 | 24 / 32 | 24 / 32 | 24 / 32 |  |
| `stack.process.measured` | 280 / 296 | 292 / 304 | 292 / 304 | 304 / 320 |  |
| `stack.process.static` | 280 / 296 | 296 / 312 | 296 / 312 | 304 / 320 |  |
| `stack.reset.measured` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `stack.reset.static` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `code.design` | 1,100 / 1,152 | 180 / 192 | 180 / 192 | 180 / 192 |  |
| `code.process` | 4,184 / 4,352 | 2,360 / 2,432 | 2,292 / 2,368 | 2,350 / 2,432 |  |
| `code.reset` | 234 / 256 | 234 / 256 | 234 / 256 | 234 / 256 |  |
<!-- ceilings:end -->
