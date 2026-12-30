# catinuum

Pitch and time for audio, built on [catenae](https://github.com/tap/catenae): analyzers that
measure a pitch, and processes that change a pitch or a duration. Its namespace is `catinuum::`.

**Status: nothing is here yet.** Its first analyzer is a pitch detector, YIN (de Cheveigné and
Kawahara, 2002), which was designed in catenae and is built here: catenae's `docs/design/yin.md`
is its design, and it arrives by pull request. After it: pitch shifting and time stretching, of
which TD-PSOLA and a phase vocoder are named and neither is designed.

catinuum builds against a checkout of catenae, and is a library like any other written on it: it
meets catenae's public contracts and uses nothing private to it.

## License

The license has not been chosen yet. [`NOTICE.md`](NOTICE.md) records what is carried in from
catenae and the commit it came from.
