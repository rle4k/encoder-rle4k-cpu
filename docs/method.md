# Experiment method

## Samples

* 64 industrial layouts converted to **DIF** (Direct Imaging Format): `DIF01`–`DIF64`.
* Source: the public Gerber RS-274X sample set published on IEEE DataPort
  (<https://dx.doi.org/10.21227/t0cy-rb10>; also on GitHub,
  `disking-cn/gerber_sample_files`). Six measured DIF samples ship in
  `data/samples/dif-samples-v1.zip`; see `data/samples/README.md` for the conversion route.
* Geometry fixed for every run: oblique factor N = 32, strip pixel width 0.5 µm
  (`pitch_width_um = 0.5`), row-block height 512 rows (`block_line = 512`).
  The strip width follows the DMD geometry: 1,920 columns × N + 512 rows =
  61,952 px. The transmitted row is 2,048 memory cells × N bits = 8,192 B
  (7,744 B of valid strip data plus 448 B of zero padding); the record columns
  `TIS` and `CS` are counted at this transmitted row width (8,192 B per row).

## Pipeline

```
Gerber RS-274X (.gbr) -> gbrcli (prebuilt, untimed) -> DIF
DIF -> libdif (geometry) -> libraster (1-bpp block bitmaps) -> encode -> decode
```

* The `.gbr` → `.dif` conversion is upstream bookkeeping, not a measured stage: it
  happens once per sample before the benchmark and is never inside a timed window.
  `redcli` itself takes `.dif` only.
* The strip is cut into row blocks of 512 rows (4 MiB per block at 61,952 px width).
* Rasterisation is outside the timed windows: it runs on supply threads that keep
  the block queue saturated and feeds the queue (the `RTC` column of the raw
  records stores the configured count: 12 in the main batch except the RLE4K and
  GZIP format directories, which recorded 8, and 8 in the sweep; it
  does not enter any reported quantity — see `docs/data-provenance.md`).
* The encode stage and the decode stage run separately (stage-exclusive wall-clock
  timing), each with RT worker threads; the main comparison uses RT = 4.
* The decode wall clock does not include the CRC check: `D` is a pure decode figure.
  The decoded output also passes a full-byte consistency check.

## Main comparison (Tables 2 and 3, Figures 5–8)

* Twelve formats: RLE4K; BaRLE; EnRLE; ZSTD1, ZSTD2, ZSTD3 (levels 1, 2 and the
  default 3); GZIP (zlib level 6); Snappy; LZ4; Brotli0, Brotli1, Brotli6
  (qualities 0, 1 and 6, the library default being 11).
* BaRLE and EnRLE are bit-level re-implementations of the two controller-side RLE
  formats of the TI DLPC900 programmer's guide (Sections 2.4.3.1–2.4.3.2). They were
  implemented outside `redcli`; their per-sample values are in the released data.
* Every sample is run three times (the `EC` column of the CSV records is the repeat
  index 1, 2, 3). A sample value is the arithmetic mean of the three repeats.
* Decode figures (`D`, stored as `D110`) come from the decode runs with the CRC check
  switched off. The raw records of these runs are released under `data/crc0/`.
* The encode-side figures (`rho`, `E`) are the recorded per-sample values in
  `data/consolidated/per_sample.csv`; the raw encode-run records are not
  redistributed.

## Thread scaling (Table 4, Figure 9)

* Sample DIF11 at RT = 2, 4, 6, 8, 10, with ET = DT = RT and rasterisation supply
  threads recorded as RTC = 8; three repeats
  per setting.
* A four-sample sweep under the same protocol adds DIF15, DIF26 and DIF59.
* These runs come from a later build whose encode path removes a per-block memory
  copy; absolute throughput is therefore higher than in Tables 2–3. Read the
  thread-scaling table for its trend and do not compare it numerically with
  Tables 2–3.
* Raw records: `data/thread-scaling/`.

## Record files

Each CSV file holds one sample for one format and one thread setting: one row per
strip per repeat. The `EC` column carries the repeat index. Column reference:
`data/crc0/FIELDS.md`.

* Sizes (`TIS`, `CS`) are in bytes.
* Durations (`WRD`, `WED`, `WDD`, `SSD`-type columns) are in milliseconds.
* `PW` is the strip pixel width in µm, `N` the oblique factor.

File name schema: `PC02_DIF01_RLE4K_N32_PW500_T4_VR82.csv` — machine tag, sample,
format tag, N, strip pixel width (`PW500` = 0.5 µm), thread count `T4` = RT 4, and
CSV schema version `VR82` = 8.2.
