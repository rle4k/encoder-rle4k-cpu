# Notice

**encoder-rle4k-cpu** (including `redcli/`, `libenrle/`, scripts, docs
authored here, packaging, and the base libraries **libdif**, **libraster**,
**librle4k**)
is licensed under the [MIT License](LICENSE)
(`SPDX-License-Identifier: MIT`).

Copyright 2026

| Library | Role | License |
|---------|------|---------|
| libdif | DIF → geometry | MIT (`deps/libdif/<ver>/LICENSE`) |
| libraster | geometry → bitmap | MIT (`deps/libraster/<ver>/LICENSE`) |
| librle4k | RLE4K encode/decode | MIT (`deps/librle4k/<ver>/LICENSE`) |

Evaluation builds of the base libraries embed a time-limited gate (see each
`deps/<name>/<ver>/VERSION`): the gate stops the run when the system clock or the
modification time of the running executable reaches 2027-12-31 00:00 UTC (valid
through 2027-12-30 UTC). Contact: **yuqp78@foxmail.com**.

`libenrle/` — the BaRLE/EnRLE comparison-format re-implementation — carries
**no evaluation gate**: it is a paper comparison baseline, not a product
library.

## Third-party components

Vendored under [`deps/`](deps/) (pins: [`deps/versions.json`](deps/versions.json)).
Summary: [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md).
Upstream licenses of third-party libraries remain as listed below.

| Component | Role | License |
|-----------|------|---------|
| zlib | GZIP / DEFLATE | zlib License |
| LZO (lzo2) | LZO2 | GPL-2.0 |
| Snappy | SNAPPY | BSD-3-Clause |
| Zstandard (zstd) | ZSTD | BSD / GPL-2.0 (dual) |
| Brotli | Brotli | MIT |
| gperftools (`libtcmalloc_minimal`) | Allocator | BSD-3-Clause |
| GoogleTest | Unit tests | BSD-3-Clause |

## Input data

Benchmark runs consume **DIF** files produced as:

1. Download sample Gerber data from any of these sources:
   - https://dx.doi.org/10.21227/t0cy-rb10
   - https://github.com/disking-cn/gerber_sample_files
2. Gerber → DIF conversion was performed with **gbrcli**, the authors' internal
   converter; it is not redistributed with this package (see
   [`docs/data-provenance.md`](docs/data-provenance.md)).

Six measured DIF samples ship as `data/samples/dif-samples-v1.zip`; the released measurement records
are under `data/`.
