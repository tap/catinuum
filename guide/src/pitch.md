<!-- Copyright 2026 Timothy Place -->

# Pitch

A pitch detector reads a signal and says, every so often, how long one cycle of it takes.
This page is about the chain ahead of the detector, what a result says and when, and
what it gets wrong.

The detector is `catinuum::yin`: steps 1 to 5 of de Cheveigné and Kawahara, "YIN, a
fundamental frequency estimator for speech and music" (J. Acoust. Soc. Am. 111(4), 2002),
its read between lags from Boersma (Proc. Institute of Phonetic Sciences 17, 1993). It is
an analyzer, as a meter is:
[Meters](https://tap.github.io/catenae/meters.html) has the tap, the hop and the result
read between calls.

## What you would naturally write

A periodic sound, moved back by one period, lies on itself. So you would keep the last
frames the callback saw, sum the squares of their differences from themselves at each
*lag*, and take the lag where the sum is least. At a host's 48 kHz, down to 40 Hz:

```cpp
{{#include ../../examples/pitch.cpp:naive}}
```

## What it costs on the target

- **It reads the wrong pitch.** The example gives it a tone of 220 Hz in eight partials.
  One period is 218.18 frames, which is no whole lag. Five periods are nearer one, so
  the least difference is at 1091 frames: 44.0 Hz. The sound repeats at every multiple
  of its period, and the least sum picks among them by accident.
- **All the work is in one call.** That reading sums 1,696,320 terms, each a subtraction,
  a multiplication and an addition, in the callback that wants the result. No
  instruction count is claimed for it: none was measured. The library's callback that
  ends a hop, below, is 29,745 instructions in all on the M4F.
- **The work grows as the square of the rate.** The window and the lags are both counted
  in the host's frames, so twice the rate is four times the terms.

The example prints the first two. Its first line, its lines at 48 kHz and its last two:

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
CATENAE_EXAMPLE_DONE ok=1
```

## What catinuum does instead

### The first dip, not the least

```cpp
{{#include ../../examples/pitch.h:detector}}
```

The type's numbers are frames of the detector's own input. It learns no rate: its design
is in cycles per sample, and its result in frames.

YIN divides the difference at each lag by the mean of the differences up to it. That
curve, d', starts at 1 and falls toward 0 where the window repeats. The detector takes
the *first* dip under a threshold, 0.1, not the least one. Then it reads the period
between lags, near that dip.

![One window's d and d' against lag: the dip at a third of the period stays over the threshold, and the first dip under it is taken.](figures/pitch/difference.svg)

The window is a vowel held at 244 Hz, whose period is 49.180 frames of the detector's.
The detector reads 49.179. At a third of the period d' falls to 0.13, which the
threshold passes over. A threshold of 0.2 takes that dip, and reads 738 Hz.

Each frame's terms are added as the frame arrives, so the sums are spread over every
call. Only the search stands in the call that ends a hop.

### The chain ahead of it

```cpp
{{#include ../../examples/pitch.h:chain}}
```

- **`sanitize`.** The filters after it are recursive, and a NaN stays in them. Without
  it, one NaN in a tone lost 250 of the next 250 results, until a reset. With it, none.
- **The decimator** brings the rate near 12 kHz. The lags are then few, and the work no
  longer grows with the host's rate.
- **The low-pass** takes down the brightness the decimator leaves under the detector's
  Nyquist, which is misread.
- **The two taps** pass the audio on and read it: a level meter, then the detector.

![What a pulse reads at 72 pitches, with the low-pass and without: without it some read an octave low, a twelfth low or nothing.](figures/pitch/low_pass.svg)

The pulse's partials are all of one level. A result is *gross* when it lies over 316
cents from the pitch. Of 24 pitches in each of three bands, 41 to 200, 200 to 800 and
800 to 2000 Hz, the chain without its low-pass reads 3, 13 and 14 gross, and 8 of the
lowest band with no pitch. The chain reads every one, within 0.02, 0.08 and 0.36 cents.

### The chain for a rate

The factor is in the chain's type, and the host learns its rate at run time.

```cpp
{{#include ../../examples/pitch.h:rate}}
```

So it picks once, and keeps two function pointers.

```cpp
{{#include ../../examples/pitch.cpp:pick}}
```

A saw at 440 Hz, through the chain for each of the nine rates, reads within 0.05 cents.

### A result every hop

```cpp
{{#include ../../examples/pitch.cpp:callback}}
```

`results_ready()` counts the hops completed since the reset. A callback that hands the
detector at most one hop sees every result. By 4, a callback is 12 frames of a hop of
120, so one in ten brings one.

A result is two numbers. The *period* is in frames of the detector's input, fractional,
and 0 where there is no pitch; `hertz()` turns it into the host's units. The
*aperiodicity* is the depth of the dip taken, on 0 to 1: how far the window was from
repeating. A pitch has one under the threshold. Silence reads a period of 0 and an
aperiodicity of exactly 1, and white noise no pitch at about 0.8, as the output shows.

It is no level. A saw scaled by -300 dB still reads its pitch, with the meter at
-321.2 dBFS. A host that wants quiet to have no pitch asks the meter.

### A result is of an instant gone by

A result compares two stretches of the past, and its period is that of their middle:
(`Window` - 1 + period) / 2 frames before the last frame read, and the chain's delay
before that. By 4 at 48 kHz the instant is 15.7 ms back at 1 kHz, 19.7 ms at 110 Hz and
27.4 ms at 41 Hz. The chain by 4 delays the detector's input by 2.56 of its frames, and
`latency_before<T>()` gives it.

On a sung line whose pitch wanders, a result lies 1.1 cents rms from the pitch at the
instant it describes, and 31 cents rms from the pitch when it comes. It is late, not
wrong.

### A new design between calls

```cpp
{{#include ../../examples/pitch.cpp:design}}
```

The designer works in `float` alone, so a host calls it where it learns its rate, and
it can refuse a spec. The next result is that of a detector which had the design from
its reset: the sums run to the type's longest lag whatever the design's range. So the
range bounds the search, and not the cost. The example's design searches lags 12 to 150,
and the tone still reads 220.00 Hz.

An image with that call links no software `double`
(`link_gate.YinImageHasNoSoftwareDouble`, over the `yin` probe on the Arm cores).

### What a callback costs

The chain by 4, in callbacks of 48 frames, 1 ms at 48 kHz. The call to budget for is the
one that ends a hop. The count is the worst call of a run that finds a period of 299
frames after many dips.

| | M4F | M33 | M55 |
|---|--:|--:|--:|
| That call, instructions | 29,745 | 29,794 | 19,467 |
| The chain's state, bytes | 8,820 | 8,820 | 8,820 |
| A call's stack, bytes | 292 | 292 | 304 |

The counts are the row `callmax_pitch_f32` of `bench/baselines.json`; the sizes are the
`yin` probe's, whose chain has no meter (`scripts/ceilings.py measure --root . --key m4f`,
in `bench/README.md`).

```sh
cmake -S . -B build-m4f -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake \
      -DCATENAE_M4_FPU=ON -DCATINUUM_BUILD_TESTS=OFF -DCATINUUM_BUILD_EXAMPLES=OFF -DCATINUUM_BUILD_CAPI=OFF \
      -DCATINUUM_BUILD_BENCH=ON
cmake --build build-m4f
python3 ../catenae/scripts/icount.py --key m4f --build-dir build-m4f/bench/icount --prefix catinuum_icount_ \
      --baselines bench/baselines.json --plugin /tmp/libinsncount.so
```

## What it does not do

**It does not track.** The paper's step 6 is left out. Nothing holds, smooths or votes on
results, so each limit below reaches the host. Each was measured on sounds made for it,
and bounds nothing.

**A change of note.** While the window holds two notes, it repeats, nearly, at their
common fundamental. From 880 to 1320 Hz every one of 240 changes read 440 Hz, the last
28.9 ms after the change. It came 2 or 3 times running, so waiting for two results that
agree does not remove it. The new note was read for good 34.5 ms after the change at the
median, and 40.4 ms at worst.

![Results across a change of note: from 880 to 1320 Hz every change reads 440 Hz while the window holds both notes.](figures/pitch/change_of_note.svg)

**Two notes at once.** A channel has one period. Two notes held together were not
measured; a window that holds two is the case above.

**The aperiodicity does not vouch for the period.** Those wrong pitches had a median of
0.080, under the threshold. A right pitch 4 dB over noise had 0.043.

**A room.** In a synthetic room, 1 m from the source, a sung saw has no pitch in 20 % of
its results. A sung vowel has none in 34 %, and 15 % lie over 316 cents high, nearly all
a twelfth above the line. A threshold of 0.2 trades one for the other: 8 % with none and
36 % high. The vowel then reads high with no room too, in 33 %.

![A sung line in a room: the saw's results have gaps, and the vowel's have gaps and runs a twelfth high.](figures/pitch/room.svg)

**Outside the range.** A tone under the type's lowest pitch, 40 Hz at 12 kHz, has no
pitch; a lower one is a type of a longer `Longest`. A tone above 0.221 cycles per sample
of the detector's input, 2650 Hz there, is read as a fraction of itself, and nothing
marks it: through the chain, 3, 4 and 5 kHz read 1500, 2000 and 1000 Hz.

**Noise.** White noise has no pitch. Noise through a resonance of Q 20 at 500 Hz is
given one in 24 % of its results. A tone 4 dB over white noise read right in every
result of 200; at 0 dB, of a saw's 200, 66 were wrong and 40 had none.

## Reference

The card is on the page of [`yin.h`](api/yin_8h.html), which lists more limits than
these. Its [requirements](requirements/requirements/yin.sdoc.html) have each with the
test that pins it, and the words are in the [glossary](glossary.md).

[Its notebook](https://github.com/tap/catinuum/blob/main/notebooks/pitch.ipynb) measures this page's numbers on the shipping code.
