# catinuum

Pitch and time for audio, built on [catenae](https://github.com/tap/catenae): analyzers that
measure a pitch, and processes that change a pitch or a duration. Its namespace is `catinuum::`.

**Status: the detector is being built.** Its first analyzer is a pitch detector, YIN (de Cheveigné
and Kawahara, 2002), which was designed in catenae and is built here by that design,
[`docs/design/yin.md`](docs/design/yin.md). What is here is the build, over a checkout of catenae
at a pinned commit (`catenae.pin`), and the design with its sketch and the record of its readings;
the detector's header and its battery arrive in the same pull request. [`PLAN.md`](PLAN.md) says
what is decided. After the detector: pitch shifting and time stretching, of
which TD-PSOLA and a phase vocoder are named and neither is designed.

catinuum builds against a checkout of catenae, and is a library like any other written on it: it
meets catenae's public contracts and uses nothing private to it.

```sh
scripts/fetch_catenae.sh                         # catenae at the pin, into ../catenae
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## License

The license has not been chosen yet. [`NOTICE.md`](NOTICE.md) records what is carried in from
catenae and the commit it came from.
