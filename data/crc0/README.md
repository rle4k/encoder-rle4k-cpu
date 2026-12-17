# `data/crc0/` — raw decode records (CRC check off)

This directory holds the raw strip-level records of the decode runs **without** the
CRC check: 12 formats × 64 samples × 3 repeats. It is the source of the decode
throughput `D` (`D110`) in Tables 2–3 and the decode points in Figures 5–8.

| Directory | Format | Rows per file |
|-----------|--------|---------------|
| `rle4k-rt4-crc0/` | RLE4K | 64 files, 3 repeats |
| `barle-rt4-crc0/` | BaRLE | 64 files, 3 repeats |
| `enrle-rt4-crc0/` | EnRLE | 64 files, 3 repeats |
| `zstd-l1-rt4-crc0/` | ZSTD level 1 | 64 files, 3 repeats |
| `zstd-l2-rt4-crc0/` | ZSTD level 2 | 64 files, 3 repeats |
| `zstd-l3-rt4-crc0/` | ZSTD default level 3 | 64 files, 3 repeats |
| `gzip-rt4-crc0/` | GZIP (zlib level 6) | 64 files, 3 repeats |
| `snappy-rt4-crc0/` | Snappy | 64 files, 3 repeats |
| `lz4-rt4-crc0/` | LZ4 | 64 files, 3 repeats |
| `brotli-q0-rt4-crc0/` | Brotli quality 0 | 64 files, 3 repeats |
| `brotli-q1-rt4-crc0/` | Brotli quality 1 | 64 files, 3 repeats |
| `brotli-q6-rt4-crc0/` | Brotli quality 6 | 64 files, 3 repeats |

File name: `PC02_DIF01_RLE4K_N32_PW500_T4_VR82.csv` — machine tag, sample, format
tag, N = 32, pixel width 0.5 µm, RT = 4, schema version 8.2.

`rho` and `D110` can be recomputed from these files (see `docs/analysis.md` and
`tools/analysis/recompute_tables.py`). The recorded `E` values in
`data/consolidated/per_sample.csv` come from the encode run; the raw encode-run
records are not redistributed.

Field reference: [`FIELDS.md`](FIELDS.md).
