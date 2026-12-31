# Glossary {#glossary}

<!-- Copyright 2026 Timothy Place -->

The words catinuum's pages use in a fixed sense beyond catenae's. Every other word, a frame, a
buffer, a chain, an analyzer, a tap, a hop, a design, a spec, has the sense of
[catenae's glossary](https://tap.github.io/catenae/api/glossary.html), and the guide prints the
same rows as these.

<!-- ANCHOR: words -->
## Pitch

| Word | Meaning |
|---|---|
| **lag** | How far back a signal is set against itself, a whole count of frames, k. A pitch detector's difference function d(k) is, at each lag, the sum over the last `Window` frames of the square of a frame less the frame k before it: small where the signal k frames back was nearly the same. A detector's design holds the lags it searches, from the *shortest lag*, the whole part of 1 over the spec's highest pitch, to the *longest lag*, 1 over its lowest raised to a whole lag, at most the `Longest` of the detector's type, and 2 and `Longest` where the spec gives no pitch; a *dip* is a lag of that range where d'(k), d(k) over the mean of d(1) to d(k), has a minimum under 1. A lag is whole; what is read between lags is a period. |
| **period** | The frames one cycle of a sound takes, as a pitch detector's result gives it: the place between lags, searched for from the dip taken, where the difference function read there is least, in frames of the detector's own input, fractional, and 0 for no pitch. A pitch is its reciprocal, in cycles per sample of that input. It is greater than the design's shortest lag less 1 and less than its longest plus 1, so it can lie a little outside the range of pitches a spec asked for. Told apart from the `Longest` of a detector's type, the longest period, a whole count of frames, that the type can search to. |
| **aperiodicity** | How far from periodic a pitch detector found its window, on [0, 1]: the *depth* of the dip taken, the least value of a parabola through d' at the dip and at the lags either side of it, held at 0 or more. It is 0 where the window repeats exactly at the dip's lag, and with a pitch it is under the design's threshold. With no pitch it is the least depth found in the design's range, and 1 where the range had no dip or the window held silence, a constant or a sample that is not finite. It is no level, which a meter beside the detector gives, and a low one does not say that the period is the sound's: a pitch read wrongly at a change of note has one under the threshold too. |
<!-- ANCHOR_END: words -->
