<!-- Copyright 2026 Timothy Place -->

# About this guide

catinuum is a library of pitch and time for audio: analyzers that measure a pitch, and
processes that change a pitch or a duration, in namespace `catinuum::`. One analyzer is
built, the pitch detector `yin`. The processes are not designed yet.

It is written on [catenae](https://tap.github.io/catenae/), and what it adds is catenae's
kind of thing. `catinuum::yin<float, 1, 300, 120, 360>` is a catenae analyzer:
`catenae::tap{detector}` puts it in a chain, the stages ahead of it in that chain are
catenae's own, and its result is read between calls, as a meter's is. So most of what a
reader needs is in catenae's guide, and is not repeated here:

- **Analyzers.** [Meters](https://tap.github.io/catenae/meters.html), which shows a `tap`,
  a hop and a result read where it is ready, and the
  [analyzer contract](https://tap.github.io/catenae/api/analyzer_contract.html).
- **Chains.** [Stages and chains](https://tap.github.io/catenae/stages_and_chains.html),
  and the [chain contract](https://tap.github.io/catenae/api/chain_contract.html).
- **Rate.** [Rate and latency](https://tap.github.io/catenae/rate_and_latency.html) and
  [Changing the rate within a family](https://tap.github.io/catenae/rate_within_a_family.html):
  the detector stands behind a decimator.
- **Memory.** [Where memory lives](https://tap.github.io/catenae/where_memory_lives.html).
- **The callback.** [The audio callback](https://tap.github.io/catenae/audio_callback.html).
- **Measuring.** [Measuring](https://tap.github.io/catenae/measuring.html), which explains
  the counts and sizes these pages quote.

The reader is catenae's: an experienced software engineer who has not worked on embedded
hardware.

## The pages

Each page has catenae's three steps: what you would naturally write, what it costs on
the target, measured, with the command that reproduces the number, and what the library
does instead, as code that compiles. Every listing is included from an example the build
compiles and the battery runs.

- [Pitch](pitch.md). The guide starts here: the lag of least difference, which reads a
  tone at a fifth of its pitch; the detector behind the chain that brings a host's rate to
  its own; what it reads, a period and an aperiodicity every hop, and the instant they
  are of; a new design between calls; and what it gets wrong, a change of note and a
  room first.
- [Glossary](glossary.md). The words these pages use in a fixed sense beyond catenae's.

The reference, with the detector's card, is at [api/](api/index.html), and the
requirements, each with the tests that pin it and their results, at
[requirements/](requirements/index.html).
