# Experiment environment

All measurements reported in the paper were taken on one machine.

## Host

| Item | Value |
|------|-------|
| Machine tag | `PC02` (the `PC` column of the CSV records) |
| CPU | Intel Core i9-13900K: 8 performance cores + 16 efficient cores, 24 cores / 32 threads |
| L1 cache | 2.1 MB total (32 KB L1I + 48 KB L1D per performance core; 64 KB L1I + 32 KB L1D per efficient core) |
| L2 cache | 32 MB |
| L3 cache | 36 MB shared |
| Memory | 128 GB, dual-channel DDR5-4200, 537.6 Gbps theoretical |
| OS | Windows 11 Pro (build 26200), x64 |

## Toolchain

| Item | Value |
|------|-------|
| Compiler | MSVC 14.44 (Visual Studio 2022, toolset v143) |
| Language | C++17 |
| Release flags | `/O2 /Oi /Gy /DNDEBUG` |
| CRT | static `/MT` |
| Link-time optimisation | off |
| Allocator | static tcmalloc (gperftools 2.16) |
| Third-party source | vcpkg, triplet `x64-windows-static` |

## Comparison libraries

| Format | Library | Version |
|--------|---------|---------|
| GZIP | zlib | 1.3.1 |
| LZ4 | LZ4 | 1.10.0 |
| Snappy | Snappy | 1.2.2 |
| ZSTD1 / ZSTD2 / ZSTD3 | Zstandard | 1.5.7 |
| Brotli0 / Brotli1 / Brotli6 | Brotli | 1.1.0 |

The LZ4 and BaRLE/EnRLE versions above are as recorded by the internal `redtt`
builds behind `data/crc0/` (see `docs/data-provenance.md`); they are not
dependencies of `redcli`, whose six built-in codecs use the `deps/` pins.

## Thread settings

| Setting | Main comparison (Tables 2, 3) | Thread scaling (Table 4) |
|---------|-------------------------------|--------------------------|
| Rasterisation supply threads (recorded as `RTC` in the raw records) | 12 (RLE4K and GZIP format directories: 8) | 8 |
| Codec threads | RT = ET = DT = 4 | RT = ET = DT ∈ {2, 4, 6, 8, 10} |
| Repeats per sample | 3 | 3 |
| Strip pixel width | 0.5 µm | 0.5 µm |
| Oblique factor N | 32 | 32 |
| Block height | 512 rows (4 MiB per block) | 512 rows |
| CRC check inside the timed decode | off | off |

`RT` is the encode/decode thread count (ET = DT = RT). Rasterisation runs on its
supply threads outside the timing windows; the configured count is recorded in the
`RTC` column of the raw records and does not enter any reported quantity.

## Builds

* `redcli` is built from this repository; the pins are in `deps/versions.json`
  (see README § Build).
* `gbrcli` (Gerber → DIF converter) is a prebuilt binary under `tools/gbrcli/`.
  It is not part of the `redcli` build.
* The main-comparison and thread-scaling batches were run by the authors' internal
  `redtt` harness (named in the manuscript, not redistributed here); the exact
  executable builds are pinned by SHA-256 in `docs/data-provenance.md`.

## Evaluation gate on the base libraries

The precompiled base libraries in `deps/` (`libdif`, `libraster`, `librle4k`) embed a
time-limited evaluation gate. The gate compares both the system clock and the
modification time of the running executable against the expiry: it refuses to run
once either reaches **2027-12-31 00:00 UTC** (the gate is valid through 2027-12-30
UTC). The refusal is printed on stderr and the run stops. Contact
**yuqp78@foxmail.com** for commercial use or to extend the evaluation period.
