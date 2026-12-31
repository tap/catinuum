# catinuum

Pitch and time for audio, built on [catenae](https://github.com/tap/catenae): analyzers that
measure a pitch, and processes that change a pitch or a duration. Its namespace is `catinuum::`.

**Status: the detector is built in `float` and `double`.** Its first analyzer is a pitch detector,
YIN (de Cheveigné and Kawahara, 2002), which was designed in catenae and is built here by that
design, [`docs/design/yin.md`](docs/design/yin.md): `yin<S, Ch, Longest, Hop, Window>`
(`include/catinuum/yin.h`), with its requirements (`requirements/yin.sdoc`) and its battery
(`tests/`), over a checkout of catenae at a pinned commit (`catenae.pin`), and its ratchet rows and
probe set ([`bench/`](bench/README.md)). Its pages are written: the example is
[`examples/pitch.h`](examples/pitch.h), the chain that stands ahead of the detector at a host's
rate, and [`examples/pitch.cpp`](examples/pitch.cpp), a host that picks it and prints the pitch in
hertz; the same chains are a C ABI ([`capi/catinuum_c.h`](capi/catinuum_c.h), the shared target
`catinuum_c`), which the executed notebook [`notebooks/pitch.ipynb`](notebooks/pitch.ipynb) measures
and draws; and the site is a guide ([`guide/`](guide/src/about.md)), whose chapter
[Pitch](guide/src/pitch.md) is the place to start, a reference and the requirements' pages, built
by catenae's `scripts/build_site.sh` and not published yet. The detector has no fixed point: a host whose samples are fixed point
converts them to `float` at the head of the chain, as the example shows. [`PLAN.md`](PLAN.md) says what is decided.
After the detector: pitch shifting and time stretching, of
which TD-PSOLA and a phase vocoder are named and neither is designed.

catinuum builds against a checkout of catenae, and is one of its *companion libraries*. Like any
library built on catenae, it meets catenae's public contracts and uses nothing private to it.

```sh
scripts/fetch_catenae.sh                         # catenae at the pin, into ../catenae
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## License

The license has not been chosen yet. [`NOTICE.md`](NOTICE.md) records what is carried in from
catenae and the commit it came from.
