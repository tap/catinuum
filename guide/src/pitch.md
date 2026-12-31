<!-- Copyright 2026 Timothy Place -->

# Pitch

A pitch detector reads a signal and says, every so often, how long one cycle of it takes.

The detector is `catinuum::yin`: steps 1 to 5 of de Cheveigné and Kawahara, "YIN, a
fundamental frequency estimator for speech and music" (J. Acoust. Soc. Am. 111(4), 2002),
its read between lags from Boersma (Proc. Institute of Phonetic Sciences 17, 1993). It is
an analyzer, as a meter is:
[Meters](https://tap.github.io/catenae/meters.html) has the tap, the hop and the result
read between calls.

## What you would naturally write

A periodic sound, moved back by one period, lies on itself. So you would keep the last
frames the callback saw, sum the squares of their differences from themselves at each
*lag*, and take the lag whose sum is least. At a host's 48 kHz, down to 40 Hz:

```cpp
{{#include ../../examples/pitch.cpp:naive}}
```

## What it costs on the target

- **It reads the wrong pitch.** The example's tone of 220 Hz in eight partials has a
  period of 218.18 frames, no whole lag. Five periods are nearer one, so
  the least difference is at 1091 frames: 44.0 Hz. The sound repeats at every multiple
  of its period, and the least sum picks among them by accident.
- **All the work is in one call.** That reading sums 1,696,320 terms in the callback that
  wants the result; its instructions were not counted. The library's call is in
  the table below.
- **The work grows as the square of the rate.** The window and the lags are both in the
  host's frames, so twice the rate is four times the terms.

The example prints the first two, among others:

```sh
scripts/fetch_catenae.sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target catinuum_example_pitch
build/examples/catinuum_example_pitch
```

```text
the least difference, at 48000 Hz: a tone of 220 Hz at a lag of 1091 frames, 44.0 Hz, after 1696320 terms
 48000 Hz, by 4:
  a tone of 220 Hz   220.00 Hz, aperiodicity 0.000,  -19.4 dBFS
  white noise       no pitch,   aperiodicity 0.796,  -20.6 dBFS
  silence           no pitch,   aperiodicity 1.000,   -inf dBFS
a design for 80 to 1000 Hz, set between calls: lags 12 to 150, the tone 220.00 Hz
q31 samples at 48000 Hz, by 4: a tone of 220 Hz 220.00 Hz, aperiodicity 0.000
CATENAE_EXAMPLE_DONE ok=1
```

## What catinuum does instead

### The first dip, not the least

```cpp
{{#include ../../examples/pitch.h:detector}}
```

The type's numbers are frames of the detector's own input. It learns no rate: its design
is in cycles per sample, its result in frames.

YIN divides the difference at each lag by the mean of the differences up to it. That
curve, d', starts at 1 and falls toward 0 where the window repeats. The detector takes
the *first* dip under a threshold, 0.1, not the least, and reads the period between
lags, near it.

![One window's d and d' against lag, with the threshold and the dip taken.](figures/pitch/difference.svg)

The window is a vowel held at 244 Hz, its period 49.180 frames of the detector's,
which reads 49.179. At a third of the period d' falls to 0.13, which the
threshold passes over. A threshold of 0.2 takes that dip, and reads 738 Hz.

Each frame's terms are added as it arrives, so those sums are spread over every call.
The call that ends a hop adds the window's three hops, and searches.

### The chain ahead of it

```cpp
{{#include ../../examples/pitch.h:chain}}
```

- **`sanitize`.** The filters after it are recursive, and keep a NaN: without it, one
  NaN in a tone lost 250 of the next 250 results, until a reset; with it, none.
- **The decimator** brings the rate near 12 kHz, so the lags are few and the
  detector's work no longer grows with the host's rate.
- **The low-pass** takes down the brightness the decimator leaves under the detector's
  Nyquist, which is misread.
- **The two taps** pass the audio on and read it: a level meter, then the detector.

![What a pulse reads at 72 pitches, with the low-pass and without: without it some read an octave low, a twelfth low or nothing.](figures/pitch/low_pass.svg)

The pulse's partials are of one level. A result is *gross* when over 316 cents
from the pitch. Of 24 pitches in each of the bands 41 to 200, 200 to 800 and
800 to 2000 Hz, the chain without its low-pass reads 3, 13 and 14 gross, and 8 of the
lowest band with no pitch. The chain reads every one, within 0.02, 0.08 and 0.36 cents.

### The chain for a rate

The factor is in the chain's type, and the host learns its rate at run time.

```cpp
{{#include ../../examples/pitch.h:rate}}
```

So it picks once, keeping two function pointers.

```cpp
{{#include ../../examples/pitch.cpp:pick}}
```

A saw at 440 Hz, through the chain for each of the nine rates, reads within 0.05 cents.

### A host in fixed point

The detector is `float`'s and `double`'s, with no fixed-point form.

```cpp
{{#include ../../examples/pitch.h:fixed}}
```

The results are, bit for bit, the float chain's of the same samples.

Given up is a core with no floating-point unit, where the float chain is too slow to use:
on such a Cortex-M4, 582 million instructions a second at 48 kHz, from the row `pitch_f32`
on `m4-softfp`, whole, over its 19,200 frames.

### A result every hop

```cpp
{{#include ../../examples/pitch.cpp:callback}}
```

`results_ready()` counts the hops completed since the reset. A callback that hands the
detector at most one hop sees every result. By 4, a callback is 12 frames of a hop of
120, so one in ten brings one.

A result is two numbers. The *period* is in frames of the detector's input, fractional,
and 0 with no pitch; `hertz()` turns it into the host's units. The
*aperiodicity* is the depth of the dip taken, on 0 to 1: how far the window was from
repeating. A pitch has one under the threshold. Silence reads a period of 0 and an
aperiodicity of exactly 1, and white noise no pitch at about 0.8.

It is no level. A saw scaled by -300 dB still reads its pitch, with the meter at
-321.2 dBFS. A host that wants quiet to have no pitch asks the meter.

### A result is of an instant gone by

A result compares two stretches of the past, and its period is that of their middle:
(`Window` - 1 + period) / 2 frames before the last frame read, and the chain's delay
before that. By 4 at 48 kHz that is 15.7 ms back at 1 kHz, 19.7 ms at 110 Hz and
27.4 ms at 41 Hz. The chain by 4 delays the detector's input by 2.56 of its frames, which
`latency_before<T>()` gives.

On a sung line whose pitch wanders, a result lies 1.1 cents rms from the pitch at the
instant it describes, and 31 cents rms from the pitch when it comes: late, not wrong.

### A new design between calls

```cpp
{{#include ../../examples/pitch.cpp:design}}
```

The designer works in `float` alone, so a host calls it where it learns its rate, and
it can refuse a spec. The next result is that of a detector which had the design from
its reset: the sums run to the type's longest lag whatever the design's range. So the
range bounds the search, not the cost. Nor does it reject a tone above it: under this
design 1200 Hz reads 600, at an aperiodicity near 0. Sines below it have no pitch.

An image with that call links no software `double`
(`link_gate.YinImageHasNoSoftwareDouble`, over the `yin` probe on the Arm cores).

### What a callback costs

The chain by 4, in callbacks of 48 frames, 1 ms at 48 kHz. Budget for the call that
ends a hop: the count is the worst of a run that finds a period of 299
frames after many dips.

| | M4F | M33 | M55 |
|---|--:|--:|--:|
| That call, instructions | 29,745 | 29,794 | 19,467 |
| The same, from q31 samples | 29,613 | 29,719 | 19,296 |
| The chain's state, bytes | 8,820 | 8,820 | 8,820 |
| Its workspace, bytes | 648 | 648 | 648 |
| A call's stack, bytes | 292 | 292 | 304 |

The counts are the rows `callmax_pitch_f32` and `callmax_pitch_q31` of
`bench/baselines.json`; the sizes are the `yin` probe's, in `bench/ceilings.json`. No chain
there has the meter.
[Measuring](https://tap.github.io/catenae/measuring.html) explains both scripts and the
plugin, built as `bench/README.md` says.

```sh
cmake -S . -B build-m4f -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake \
      -DCATENAE_M4_FPU=ON -DCATINUUM_BUILD_TESTS=OFF -DCATINUUM_BUILD_EXAMPLES=OFF -DCATINUUM_BUILD_CAPI=OFF \
      -DCATINUUM_BUILD_BENCH=ON
cmake --build build-m4f
python3 ../catenae/scripts/icount.py --key m4f --build-dir build-m4f/bench/icount --prefix catinuum_icount_ \
      --baselines bench/baselines.json --plugin /tmp/libinsncount.so
cmake -S . -B build-size -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake \
      -DCATENAE_M4_FPU=ON -DCATINUUM_BUILD_TESTS=OFF -DCATINUUM_BUILD_EXAMPLES=OFF -DCATINUUM_BUILD_CAPI=OFF \
      -DCATINUUM_BUILD_BENCH=ON
cmake --build build-size
python3 ../catenae/scripts/ceilings.py measure --root . --key m4f --build-dir build-size
```

## What it does not do

**It does not track.** The paper's step 6 is left out. Nothing holds, smooths or votes on
results, so each limit below reaches the host. Each was measured on sounds made for it,
and bounds nothing.

**A change of note.** While the window holds two notes, it repeats, nearly, at their
common fundamental. Between 880 and 1320 Hz, up and down, all 240 changes read 440 Hz,
the last 28.9 ms after the change. It came 2 or 3 times running, so waiting for two
results that agree does not remove it. The new note was read for good after 34.5 ms at
the median, 40.4 ms at worst. Between 440 and 660 Hz 5 changes of 1,200 read 220 Hz:
most results have no pitch while the window holds both.

![Results across changes of note from 880 to 1320 Hz, with the readings of 440 Hz.](figures/pitch/change_of_note.svg)

**Two notes at once.** A channel has one period. Two notes held together were not
measured; a window that holds two is the case above.

**The aperiodicity does not vouch for the period.** The 440 Hz readings had a median of
0.080, under the threshold. A right pitch 4 dB over noise had 0.043.

**A room.** In a synthetic room of 0.38 s of reverberation, 1 m from the source, a sung
saw has no pitch in 20 % of its results, and in 71 % at 1.00 s. A sung vowel has none in
34 %, and 15 % of its pitches lie over 316 cents high, nearly all a twelfth. A threshold
of 0.2 trades one for the other: 8 % with none and 36 % of the pitches high, and with no
room 33 %.

![A sung line in a room: the saw's results have gaps, and the vowel's have gaps and runs a twelfth high.](figures/pitch/room.svg)

**Outside the range.** A sine under the type's lowest pitch, 40 Hz at 12 kHz, has no
pitch; a lower one is a type of a longer `Longest`. With the example's highest of 0.175
cycles per sample, a tone above 0.221, 2650 Hz there, is read as a fraction of itself, and
nothing marks it: through the chain, 3, 4 and 5 kHz read 1500, 2000 and 1000 Hz.

**Noise.** Noise through a resonance of Q 20 at 500 Hz is given a pitch in 24 % of its
results. A tone 4 dB over white noise read right in every result of 200; at 0 dB, of a
saw's 200, 66 were wrong and 40 had none.

## Reference

The card, with more limits, is on the page of [`yin.h`](api/yin_8h.html). Its
[requirements](requirements/requirements/yin.sdoc.html) have each with the test that pins
it, and the words are in the [glossary](glossary.md).

[Its notebook](https://github.com/tap/catinuum/blob/main/notebooks/pitch.ipynb) measures most of this page's numbers on the shipping code;
the rest are the example's, the requirements' and `bench/`'s.
